#include <unistd.h> 
#include <string.h>
#include <stdlib.h>
#include <sys/wait.h>

#define MSG "Bienvenue dans le shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "
#define EXIT_MSG "Bye bye...\n"
#define EXIT_CMD "exit"
#define MAX_MSG_LEN 1024     // limite de securité

void my_print(const char *str) { // const va permettre au texte de ne jamais être modifié
    write(STDOUT_FILENO, str, strnlen(str, MAX_MSG_LEN));
}

int main(void) {
    char buffer[MAX_MSG_LEN];
    ssize_t bytes_read;

    my_print(MSG);

    while (1) {
        my_print(PROMPT);
        bytes_read = read(STDIN_FILENO, buffer, MAX_MSG_LEN - 1);

        // exit avec ctrl + D
        if (bytes_read == 0) {
            my_print("\n");
            my_print(EXIT_MSG);
            break;
        }

    if (bytes_read == 0) {
            my_print("\n");
            my_print(EXIT_MSG);
            break;
        }

        // Ignore si utilisateur appuie touche Entrée sans rien écrire
        if (bytes_read == 1) {
            continue;
        }

        buffer[bytes_read - 1] = '\0'; // ici le retour à la ligne est remplacé par la fin de chaîne '\0'

        // Quitte le shell si on écrit "exit"
        if (strncmp(buffer, EXIT_CMD, strnlen(EXIT_CMD, MAX_MSG_LEN)) == 0 && bytes_read == 5) {
            my_print(EXIT_MSG);
            break;
        }

        pid_t pid = fork(); \\ clonage
        if (pid == 0) {
            // Le processus fils exécute la commande demandée
            execlp(buffer, buffer, (char *)NULL);
            exit(EXIT_FAILURE); // Arrête le fils si la commande n'existe pas
        } else if (pid > 0) {
            // Le processus père attend que le fils ait terminé
            wait(NULL);
        }
    }
    return 0;
}

