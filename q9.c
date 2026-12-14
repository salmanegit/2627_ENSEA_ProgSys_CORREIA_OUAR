#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>      // pour perror et snprintf
#include <sys/wait.h>
#include <time.h>       // pour clock_gettime
#include <fcntl.h>      // pour open
#include <sys/resource.h>  // pour wait4

#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "
#define PROMPT_EXIT "enseash [exit:%d|%ldms] %% "
#define PROMPT_SIGN "enseash [sign:%d|%ldms] %% "
#define PROMPT_JOBS "enseash [%d&] %% "
#define JOB_STARTED_MSG "[%d] %d\n"
#define JOB_ENDED_MSG "[%d]+ Ended: %s\n"
#define TOO_MANY_JOBS_MSG "Erreur : trop de commandes en arriere-plan\n"
#define BACKGROUND_SYM "&"
#define EXIT_MSG "Bye bye...\n"
#define EXIT_CMD "exit"
#define NEWLINE "\n"
#define ARG_SEPARATORS " \t"
#define REDIR_IN "<"
#define REDIR_OUT ">"
#define PIPE_SYM "|"
#define MISSING_FILE_MSG "Erreur : nom de fichier manquant apres la redirection\n"
#define MISSING_CMD_MSG "Erreur : commande manquante autour de |\n"
#define FILE_PERMISSIONS 0644    // rw-r--r--
#define MAX_MSG_LEN 1024
#define BUF_SIZE 128
#define PROMPT_SIZE 64
#define MAX_ARGS 32
#define MAX_JOBS 16
#define MS_PER_SEC 1000
#define NS_PER_MS 1000000

// une commande lancee en arriere-plan
typedef struct {
    int active;                 // 1 si la case est utilisee
    pid_t pid;
    char command[BUF_SIZE];     // texte de la commande, pour l'affichage
    struct timespec start;      // heure de lancement
} BackgroundJob;

BackgroundJob jobs[MAX_JOBS];   // le numero du job affiche = indice + 1

void display_message(const char *msg) {
    write(STDOUT_FILENO, msg, strnlen(msg, MAX_MSG_LEN));
}

// lit une ligne et remplace le \n final par \0
ssize_t read_command(char *buffer) {
    ssize_t nb_read = read(STDIN_FILENO, buffer, BUF_SIZE - 1);  // -1 pour garder la place du \0
    if (nb_read <= 0) {
        return nb_read;
    }
    if (buffer[nb_read - 1] == '\n') {
        buffer[nb_read - 1] = '\0';
    } else {
        buffer[nb_read] = '\0';
    }
    return nb_read;
}

// decoupe la ligne en mots : args[0] = commande, puis les arguments, puis NULL
int parse_command(char *line, char **args) {
    int nb_args = 0;
    char *word = strtok(line, ARG_SEPARATORS);

    while (word != NULL && nb_args < MAX_ARGS - 1) {   // -1 pour garder la place du NULL
        args[nb_args] = word;
        nb_args++;
        word = strtok(NULL, ARG_SEPARATORS);
    }
    args[nb_args] = NULL;   // execvp a besoin d'un NULL a la fin
    return nb_args;
}

// ouvre le fichier et le branche sur l'entree ou la sortie standard (target_fd)
void redirect(const char *filename, int flags, int target_fd) {
    int fd = open(filename, flags, FILE_PERMISSIONS);
    if (fd == -1) {
        perror(filename);
        exit(EXIT_FAILURE);
    }
    dup2(fd, target_fd);    // target_fd pointe maintenant sur le fichier
    close(fd);              // l'ancien descripteur ne sert plus
}

// cherche < et > dans args, fait les redirections et les retire de args
// appelee dans le fils, juste avant exec
void apply_redirections(char **args) {
    for (int i = 0; args[i] != NULL; i++) {
        int is_in = (strncmp(args[i], REDIR_IN, BUF_SIZE) == 0);
        int is_out = (strncmp(args[i], REDIR_OUT, BUF_SIZE) == 0);
        if (!is_in && !is_out) {
            continue;
        }
        if (args[i + 1] == NULL) {
            display_message(MISSING_FILE_MSG);
            exit(EXIT_FAILURE);
        }
        if (is_in) {
            redirect(args[i + 1], O_RDONLY, STDIN_FILENO);
        } else {
            redirect(args[i + 1], O_WRONLY | O_CREAT | O_TRUNC, STDOUT_FILENO);
        }
        args[i] = NULL;     // la commande s'arrete avant le symbole
        i++;                // on saute le nom du fichier
    }
}

// cherche "|" dans args : coupe le tableau en deux et renvoie la commande de droite (ou NULL)
char **split_pipe(char **args) {
    for (int i = 0; args[i] != NULL; i++) {
        if (strncmp(args[i], PIPE_SYM, BUF_SIZE) == 0) {
            args[i] = NULL;             // arrete la commande de gauche
            return &args[i + 1];        // renvoie le debut de la commande de droite
        }
    }
    return NULL;                        // pas de pipe trouve
}

// duree en millisecondes entre deux instants
long elapsed_ms(struct timespec start, struct timespec end) {
    return (end.tv_sec - start.tv_sec) * MS_PER_SEC
         + (end.tv_nsec - start.tv_nsec) / NS_PER_MS;
}

// met a jour le prompt selon le status de fin
void update_prompt(char *current_prompt, int status, long duration) {
    if (WIFEXITED(status)) {
        snprintf(current_prompt, PROMPT_SIZE, PROMPT_EXIT, WEXITSTATUS(status), duration);
    } else if (WIFSIGNALED(status)) {
        snprintf(current_prompt, PROMPT_SIZE, PROMPT_SIGN, WTERMSIG(status), duration);
    }
}

// execute deux commandes reliees par un tube : left_args | right_args
void execute_piped_commands(char **left_args, char **right_args, char *current_prompt) {
    if (left_args[0] == NULL || right_args[0] == NULL) {
        display_message(MISSING_CMD_MSG);
        return;
    }

    int pipefd[2];
    if (pipe(pipefd) == -1) {
        perror("pipe");
        return;
    }

    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);

    // Fils 1 : commande de gauche (ecrit dans le pipe)
    pid_t pid1 = fork();
    if (pid1 == -1) {
        perror("fork");
        return;
    }
    if (pid1 == 0) {
        dup2(pipefd[1], STDOUT_FILENO); // la sortie standard va vers l'entree du pipe
        close(pipefd[0]);
        close(pipefd[1]);
        apply_redirections(left_args);
        execvp(left_args[0], left_args);
        perror(left_args[0]);
        exit(EXIT_FAILURE);
    }

    // Fils 2 : commande de droite (lit depuis le pipe)
    pid_t pid2 = fork();
    if (pid2 == -1) {
        perror("fork");
        return;
    }
    if (pid2 == 0) {
        dup2(pipefd[0], STDIN_FILENO);  // l'entree standard lit depuis la sortie du pipe
        close(pipefd[0]);
        close(pipefd[1]);
        apply_redirections(right_args);
        execvp(right_args[0], right_args);
        perror(right_args[0]);
        exit(EXIT_FAILURE);
    }

    // Pere : ferme les deux bouts du pipe et attend les deux fils
    close(pipefd[0]);
    close(pipefd[1]);

    int status1, status2;
    wait4(pid1, &status1, 0, NULL);
    wait4(pid2, &status2, 0, NULL);

    clock_gettime(CLOCK_MONOTONIC, &end);
    update_prompt(current_prompt, status2, elapsed_ms(start, end));
}

// nombre de commandes encore en cours en arriere-plan
int count_active_jobs(void) {
    int count = 0;
    for (int i = 0; i < MAX_JOBS; i++) {
        if (jobs[i].active) {
            count++;
        }
    }
    return count;
}

// lance une commande en arriere-plan, sans attendre sa fin
void launch_background(char **args, const char *command_line) {
    int slot = -1;
    for (int i = 0; i < MAX_JOBS; i++) {
        if (!jobs[i].active) {
            slot = i;
            break;
        }
    }
    if (slot == -1) {
        display_message(TOO_MANY_JOBS_MSG);
        return;
    }

    struct timespec start;
    clock_gettime(CLOCK_MONOTONIC, &start);

    pid_t pid = fork();
    if (pid == -1) {
        perror("fork");
        return;
    }
    if (pid == 0) {
        // fils
        apply_redirections(args);
        execvp(args[0], args);
        perror(args[0]);
        exit(EXIT_FAILURE);
    }

    // pere : on enregistre le job et on rend la main tout de suite
    jobs[slot].active = 1;
    jobs[slot].pid = pid;
    jobs[slot].start = start;
    strncpy(jobs[slot].command, command_line, BUF_SIZE - 1);
    jobs[slot].command[BUF_SIZE - 1] = '\0';

    char msg[PROMPT_SIZE];
    snprintf(msg, PROMPT_SIZE, JOB_STARTED_MSG, slot + 1, pid);
    display_message(msg);
}

// verifie, sans bloquer, si des commandes en arriere-plan sont terminees
void check_background_jobs(char *current_prompt) {
    for (int i = 0; i < MAX_JOBS; i++) {
        if (!jobs[i].active) {
            continue;
        }
        int status;
        pid_t ended = wait4(jobs[i].pid, &status, WNOHANG, NULL);  // WNOHANG : ne bloque pas
        if (ended != jobs[i].pid) {
            continue;   // toujours en cours
        }

        struct timespec end;
        clock_gettime(CLOCK_MONOTONIC, &end);

        char msg[BUF_SIZE + PROMPT_SIZE];
        snprintf(msg, sizeof(msg), JOB_ENDED_MSG, i + 1, jobs[i].command);
        display_message(msg);

        update_prompt(current_prompt, status, elapsed_ms(jobs[i].start, end));
        jobs[i].active = 0;
    }
}

void execute_command(char **args, char *current_prompt) {
    char **right_args = split_pipe(args);
    if (right_args != NULL) {
        execute_piped_commands(args, right_args, current_prompt);
        return;
    }

    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);     // depart du chrono

    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        return;
    }

    if (pid == 0) {
        // fils
        apply_redirections(args);
        execvp(args[0], args);
        perror(args[0]);        // on n'arrive ici que si exec a échoué
        exit(EXIT_FAILURE);
    }

    // pere : on attend CE fils precis, pas un job en arriere-plan
    int status;
    wait4(pid, &status, 0, NULL);
    clock_gettime(CLOCK_MONOTONIC, &end);       // arret du chrono
    update_prompt(current_prompt, status, elapsed_ms(start, end));
}

int main(void) {
    char buffer[BUF_SIZE];
    char command_line[BUF_SIZE];                 // copie de la ligne, avant decoupage
    char *args[MAX_ARGS];
    char current_prompt[PROMPT_SIZE] = PROMPT;   // prompt initial
    char jobs_prompt[PROMPT_SIZE];

    display_message(WELCOME_MSG);

    while (1) {
        check_background_jobs(current_prompt);

        int nb_jobs = count_active_jobs();
        if (nb_jobs > 0) {
            snprintf(jobs_prompt, PROMPT_SIZE, PROMPT_JOBS, nb_jobs);
            display_message(jobs_prompt);
        } else {
            display_message(current_prompt);
        }

        ssize_t nb_read = read_command(buffer);
        if (nb_read == 0) {
            display_message(NEWLINE);
            display_message(EXIT_MSG);
            break;              // Ctrl+D
        }
        if (nb_read < 0) {
            perror("read");
            break;              // erreur de lecture
        }

        strncpy(command_line, buffer, BUF_SIZE);   // strtok va modifier buffer

        int nb_args = parse_command(buffer, args);
        if (nb_args == 0) {
            continue;           // ligne vide ou que des espaces
        }
        if (strncmp(args[0], EXIT_CMD, BUF_SIZE) == 0) {
            display_message(EXIT_MSG);
            break;              // commande exit saisie
        }

        // un & a la fin : on lance en arriere-plan
        if (strncmp(args[nb_args - 1], BACKGROUND_SYM, BUF_SIZE) == 0) {
            args[nb_args - 1] = NULL;
            if (nb_args > 1) {
                launch_background(args, command_line);
            }
            continue;
        }

        execute_command(args, current_prompt);
    }

    return EXIT_SUCCESS;
}
