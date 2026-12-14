# 2627_ENSEA_ProgSys_CORREIA_OUAR

### Question 1 : Affichage d'un message d'accueil, suivi d'un prompt simple

L'objectif est d'afficher un message de bienvenue puis un prompt `enseash %` en respectant les contraintes du TP (pas de `printf`) et utilisation des fonctions sécurisées de `<string.h>`.

Nous utilisons l'appel système `write()` sur la sortie standard `STDOUT_FILENO` couplé à `strnlen()` et une constante de sécurité `MAX_MSG_LEN` pour éviter tout dépassement mémoire.

<img width="843" height="131" alt="image" src="https://github.com/user-attachments/assets/22fb3e32-6806-4059-b7ec-c111b89c21ea" />

### Question 2 : Exécution de la commande saisie et retour au prompt (REPL : read–eval–print loop)

Dans cette partie, on met en place la boucle principale du shell pour lire une commande au clavier, l'exécuter, puis réafficher le prompt (enseash %).

La fonction `read_command` lit ce qui est écrit au clavier avec `read(STDIN_FILENO, ...)` et remplace  ('\n') par ('\0') pour que le nom de la commande soit reconnu par le système.

Ensuite, `execute_command` utilise `fork()` pour dupliquer le processus en un père et un fils. Le fils (`pid == 0`) lance la commande demandée via `execlp()`. Si elle n'existe pas, `perror()` affiche l'erreur et `exit(EXIT_FAILURE)` arrête le fils immédiatement. Pendant ce temps, le père attend la fin du fils avec `wait(&status)` avant de réafficher le prompt.

On teste alors plusieurs commandes valides (`date`, `ls`, `hostname`) puis une commande inexistante (`toto`) pour vérifier que le shell affiche l'erreur sans planter et redonne bien la main.
<img width="871" height="224" alt="image" src="https://github.com/user-attachments/assets/1765a0bb-1fb9-4d64-8ba6-d2abc501299e" />



### Question 3 : Gestion de la sortie du shell avec la commande "exit" ou un <ctrl>+d

Dans cette partie, on ajoute deux conditions dans la boucle principale pour quitter le shell proprement avant d'essayer d'exécuter une commande :

Si l'utilisateur fait `Ctrl+D`, le terminal ferme l'entrée standard et `read_command` renvoie `0` (`nb_read == 0`). On affiche un retour à la ligne puis `Bye bye...` avant de sortir de la boucle avec `break`.
Si l'utilisateur tape `exit`, on le détecte avec `strncmp(buffer, EXIT_CMD, BUF_SIZE) == 0`, puis on affiche `Bye bye...` et on sort de la boucle de la même manière.

On teste alors les deux façons de quitter le shell pour vérifier qu'il affiche bien `Bye bye...` et rend la main au terminal Ubuntu.


<img width="436" height="113" alt="image" src="https://github.com/user-attachments/assets/8e1531a4-6195-4221-931b-470dde62aa89" />


### Question 4 : Affichage du code de retour (ou du signal) de la commande précédente dans le prompt
Dans cette partie, on va afficher dans le prompt comment s'est terminée la commande précédente.

[exit:0] : le programme s'est terminé normalement et signale que tout s'est bien passé.  
[exit:N] avec N ≠ 0 : le programme s'est terminé de lui-même en signalant une erreur.
Par exemple, ls fichier_inexistant donne [exit:2].  Le programme a bien tourné, il dit juste que sa tâche a échoué.

[sign:9] :le programme a été tué de l'extérieur par le signal n°9 (SIGKILL).

  
Pour cela, on récupère la variable `status` remplie par `wait(&status)` dans le processus
père, puis on la décode avec les macros de `<sys/wait.h>` :
- `WIFEXITED(status)` est vrai si le fils s'est terminé normalement ; `WEXITSTATUS(status)`
  donne alors son code de retour ;
- `WIFSIGNALED(status)` est vrai s'il a été tué par un signal ; `WTERMSIG(status)` donne
  alors le numéro du signal.

Le prompt est stocké dans un tableau current_prompt déclaré dans main. On le donne à execute_command, qui, une fois la commande terminée, y écrit le nouveau prompt (par exemple enseash [exit:0] % ) grâce à snprintf. Au tour de boucle suivant, main affiche ce tableau : on voit donc le résultat de la commande précédente.

On execute alors différents programmes dans le shell afin d'afficher les différents codes de retour en finissant par le programme yes qui va afficher des y à l'infini.

<img width="445" height="236" alt="image" src="https://github.com/user-attachments/assets/54f7489a-e3fd-4f60-aa8f-0791ed427a02" />





<img width="430" height="202" alt="image" src="https://github.com/user-attachments/assets/4d510a04-19e4-450a-a902-979f24cb8949" />  

  
On ouvre un autre terminal puis on tape  le code permettant de tuer le programme en cours (9 est le numéro de ce signal)
<img width="1132" height="188" alt="image" src="https://github.com/user-attachments/assets/5c2b920f-e5fd-4cf3-a06a-8e12482ab381" />  

Ainsi, en revenant sur le terminal on voit [sign : 9] ce qui veut dire que le programme a été tué de l'extérieur par le signal n°9 (SIGKILL)

<img width="430" height="202" alt="image" src="https://github.com/user-attachments/assets/e76c3208-323e-448b-beca-c8758b47e4a8" />  


### Question 5 : Mesure du temps d’exécution de la commande en utilisant l’appel clock_gettime 

Ici, on va mesurer le temps d'exécution d'un programme en activant un chronomètre avant de lancer la commande (le chrono démarre avant le fork, s'arrête après le wait, et duration est passé en plus aux deux snprintf). On lance ce chrono dans le père car c'est lui qui voit les programmes commencer et finir. De plus, on utilise CLOCK_MONOTONIC car elle est indépendante de l'heure du PC qui peut être modifiée

<img width="437" height="241" alt="image" src="https://github.com/user-attachments/assets/36f45dfc-8a48-47a9-bcec-0de9e0fd5ff3" />

### Question 6 : Exécution d'une commande complexe (avec arguments)

execlp ne lançait que le nom du programme, sans ses arguments. Ici, on permet au shell d'exécuter des commandes complètes comme `ls -l -a` ou `sleep 2`.

On ajoute la fonction `parse_command` qui coupe la ligne saisie en mots grâce à `strtok()` en utilisant l'espace et la tabulation (`" \t"`) comme séparateurs :

`args[0]` contient le nom de la commande ;
les cases suivantes contiennent les arguments ;
la dernière case = `NULL` pour indiquer la fin du tableau.

strtok ne copie pas les mots : il remplace chaque séparateur de la ligne par un \0, et chaque case de args pointe directement sur le début d'un mot dans buffer.

Dans `execute_command`, le processus fils remplace alors `execlp` par `execvp(args[0], args)`, prenant le nom du programme et le tableau complet de ses arguments. On teste ensuite avec des commandes à arguments comme `sleep 2` ou `ls -l` pour vérifier que le shell les exécute et mesure bien leur durée.

<img width="1004" height="406" alt="image" src="https://github.com/user-attachments/assets/8f17c824-1ae0-40ce-a276-7ae34a72a6ac" />




### Question 7 : Gestion des redirections vers stdin et stdout avec ‘<’ et ‘>’ 

`>` : Maintenant, au lieu d'écrire directement sur l'écran, la sortie de la commande est écrite dans un fichier (créé s'il n'existe pas). Cette modification se fait dans le fils car si le père le faisait il écrirait le prompt dans le fichier et y resterait bloqué pour toutes les prochaines commandes. 


`<` : Dans l'autre sens, la commande lit depuis un fichier au lieu du clavier (wc -l < fichier.txt compte les lignes du fichier, sans que tu tapes quoi que ce soit).

Pour cela, dans le fils, juste avant execvp, on ouvre le fichier avec open, puis dup2 fait pointer la sortie standard (descripteur 1) ou l'entrée standard (descripteur 0) vers ce fichier. Le programme lancé écrit ou lit donc dans le fichier sans le savoir. On retire ensuite > ou < et le nom du fichier de la liste des arguments, pour que la commande ne les reçoive pas.

<img width="433" height="317" alt="image" src="https://github.com/user-attachments/assets/9516b7c2-586e-4829-95f9-ec22594d49d6" />


### Question 8 : Gestion de la redirection de type pipe avec ‘|’.

Ajout du pipe `|` (par exemple `ls | wc -l`) pour envoyer la sortie d'une commande vers l'entrée d'une autre.

`split_pipe` coupe la ligne au niveau du `|` en deux tableaux d'arguments (`left_args` et `right_args`). `execute_piped_commands` crée un tube avec `pipe(pipefd)` et lance deux processus fils reliés par `dup2()` : le premier écrit dans `pipefd[1]` et le second lit dans `pipefd[0]`. Le père ferme le tube, attend les deux fils avec `waitpid()`, puis affiche le code de retour de la dernière commande dans le prompt.

Chaque processus ferme les bouts du tube qu'il n'utilise pas, le père compris. C'est indispensable : la commande de droite ne reçoit la fin des données que lorsque plus aucun processus n'a le bout écriture ouvert. Sans ces close, wc attendrait indéfiniment, et le shell resterait bloqué.

<img width="464" height="560" alt="image" src="https://github.com/user-attachments/assets/9f49ce79-fdf3-4f60-8549-59539016883b" />



### Question 9 : Envoi du prompt immédiat avec ‘&’ (exécution de programmes en arrière plan)

Avec un `&` à la fin (par exemple `sleep 10 &`), le shell lance la commande sans attendre sa fin : il affiche le numéro du job et son PID, puis rend la main tout de suite. Le prompt indique le nombre de jobs en cours : `enseash [1&] %`.

Les jobs sont stockés dans un tableau de structures `BackgroundJob` (PID, commande, heure de lancement). À chaque tour de boucle, `wait4` avec l'option `WNOHANG` vérifie sans bloquer si l'un d'eux est terminé. Si c'est le cas, on affiche `[1]+ Ended: ...` et son code de retour dans le prompt.

On a aussi remplacé `wait` par `wait4(pid, ...)` pour les commandes normales, afin d'attendre le bon fils et de ne pas récupérer par erreur un job en arrière-plan.

<img width="435" height="210" alt="image" src="https://github.com/user-attachments/assets/c97c7b6c-faa5-45d3-a1ed-59c773c4cd1e" />
  
La fin d'une commande en arrière-plan n'est détectée qu'au tour de boucle suivant, c'est-à-dire quand l'utilisateur valide une commande. La durée affichée va donc jusqu'à ce moment, et non jusqu'à la fin réelle du processus. Une mesure exacte demanderait d'intercepter le signal `SIGCHLD`.
