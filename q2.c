#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>      // pour perror
#include <sys/wait.h>

#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "
#define MAX_MSG_LEN 1024
#define BUF_SIZE 128

void display_message(const char *msg) {
    write(STDOUT_FILENO, msg, strnlen(msg, MAX_MSG_LEN));
}

// lit une ligne au clavier et remplace le \n final par \0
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

void execute_command(const char *cmd) {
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
    wait(&status);              // status servira a la Q4
}

int main(void) {
    char buffer[BUF_SIZE];

    display_message(WELCOME_MSG);

    while (1) {
        display_message(PROMPT);

        ssize_t nb_read = read_command(buffer);
        if (nb_read <= 0) {
            break;              // Ctrl+D ou erreur, traite proprement a la Q3
        }
        if (buffer[0] == '\0') {
            continue;           // ligne vide
        }

        execute_command(buffer);
    }

    return EXIT_SUCCESS;
}
