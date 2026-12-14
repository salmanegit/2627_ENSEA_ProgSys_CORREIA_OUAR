#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>      // pour perror et snprintf
#include <sys/wait.h>

#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "
#define PROMPT_EXIT "enseash [exit:%d] %% "
#define PROMPT_SIGN "enseash [sign:%d] %% "
#define EXIT_MSG "Bye bye...\n"
#define EXIT_CMD "exit"
#define NEWLINE "\n"
#define MAX_MSG_LEN 1024
#define BUF_SIZE 128
#define PROMPT_SIZE 64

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

void execute_command(const char *cmd, char *current_prompt) {
    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        return;
    }

    if (pid == 0) {
        // fils
        execlp(cmd, cmd, (char *)NULL);
        perror(cmd);            // on n'arrive ici que si exec a échoué
        exit(EXIT_FAILURE);
    }

    // pere
    int status;
    wait(&status);

    // mise à jour du prompt selon la fin du fils
    if (WIFEXITED(status)) {
        snprintf(current_prompt, PROMPT_SIZE, PROMPT_EXIT, WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        snprintf(current_prompt, PROMPT_SIZE, PROMPT_SIGN, WTERMSIG(status));
    }
}

int main(void) {
    char buffer[BUF_SIZE];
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
        if (buffer[0] == '\0') {
            continue;           // ligne vide
        }
        if (strncmp(buffer, EXIT_CMD, BUF_SIZE) == 0) {
            display_message(EXIT_MSG);
            break;              // commande exit saisie
        }

        execute_command(buffer, current_prompt);
    }

    return EXIT_SUCCESS;
}
