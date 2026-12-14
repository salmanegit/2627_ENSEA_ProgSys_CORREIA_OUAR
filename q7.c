#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>      // pour perror et snprintf
#include <sys/wait.h>
#include <time.h>       // pour clock_gettime
#include <fcntl.h>      // pour open

#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "
#define PROMPT_EXIT "enseash [exit:%d|%ldms] %% "
#define PROMPT_SIGN "enseash [sign:%d|%ldms] %% "
#define EXIT_MSG "Bye bye...\n"
#define EXIT_CMD "exit"
#define NEWLINE "\n"
#define ARG_SEPARATORS " \t"
#define REDIR_IN "<"
#define REDIR_OUT ">"
#define MISSING_FILE_MSG "Erreur : nom de fichier manquant apres la redirection\n"
#define FILE_PERMISSIONS 0644    // rw-r--r--
#define MAX_MSG_LEN 1024
#define BUF_SIZE 128
#define PROMPT_SIZE 64
#define MAX_ARGS 32
#define MS_PER_SEC 1000
#define NS_PER_MS 1000000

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

// duree en millisecondes entre deux instants
long elapsed_ms(struct timespec start, struct timespec end) {
    return (end.tv_sec - start.tv_sec) * MS_PER_SEC
         + (end.tv_nsec - start.tv_nsec) / NS_PER_MS;
}

void execute_command(char **args, char *current_prompt) {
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

    // pere
    int status;
    wait(&status);
    clock_gettime(CLOCK_MONOTONIC, &end);       // arret du chrono
    long duration = elapsed_ms(start, end);

    // mise à jour du prompt selon la fin du fils
    if (WIFEXITED(status)) {
        snprintf(current_prompt, PROMPT_SIZE, PROMPT_EXIT, WEXITSTATUS(status), duration);
    } else if (WIFSIGNALED(status)) {
        snprintf(current_prompt, PROMPT_SIZE, PROMPT_SIGN, WTERMSIG(status), duration);
    }
}

int main(void) {
    char buffer[BUF_SIZE];
    char *args[MAX_ARGS];
    char current_prompt[PROMPT_SIZE] = PROMPT;   // prompt initial

    display_message(WELCOME_MSG);

    while (1) {
        display_message(current_prompt);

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

        int nb_args = parse_command(buffer, args);
        if (nb_args == 0) {
            continue;           // ligne vide ou que des espaces
        }
        if (strncmp(args[0], EXIT_CMD, BUF_SIZE) == 0) {
            display_message(EXIT_MSG);
            break;              // commande exit saisie
        }

        execute_command(args, current_prompt);
    }

    return EXIT_SUCCESS;
}
