#include <unistd.h> 
#include <string.h>
#define MSG "Bienvenue dans le shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "
#define MAX_MSG_LEN 1024 // limite de sécurité

void my_print(const char *str) { // const va permettre au texte de ne jamais être modifié
    write(STDOUT_FILENO, str, strnlen(str, MAX_MSG_LEN)); // représente la sortie qui est l'ecran du terminal, l'adresse en mémoire, taille du texte
}
int main(void) {
    my_print(MSG);
    my_print(PROMPT);
    return 0;
}

