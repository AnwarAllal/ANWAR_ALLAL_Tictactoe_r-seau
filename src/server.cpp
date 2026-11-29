#include <stdio.h>

int main(void){
    printf("Serveur demarre\n");
    return 0;
}

/* ---------------------------------------------------------------
   Ancien code (version Linux), garde pour les etapes 2 et 5
   ---------------------------------------------------------------

#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>

typedef int SOCKET;
#define NB_PARTIES 4
#define JOUEURS_PAR_PARTIE 2
#define MAX_CLIENTS (NB_PARTIES * JOUEURS_PAR_PARTIE)

typedef struct {
    SOCKET joueur[2];
    char grille[9];
    int tour;
    int terminee;
} partie;

partie parties[NB_PARTIES] = {0};

#define PORT_NUM 6969
int main(void){
    int s_res;
    struct addrinfo hints;
    struct addrinfo *result, *rp;
    SOCKET sock;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;
    hints.ai_protocol = 0;
    hints.ai_canonname = NULL;
    hints.ai_addr = NULL;
    hints.ai_next = NULL;

    s_res = getaddrinfo(NULL,PORT_NUM, &hints, &result);

    for (rp = result; rp != NULL; rp = rp->ai_next) {
        sock = socket(rp->ai_family, rp->ai_socktype,
                    rp->ai_protocol);
        if (sock == -1)
            continue;

        if (bind(sock, rp->ai_addr, rp->ai_addrlen) == 0)
            break;

        listen(sock, LISTEN_BACKLOG)
    }
    struct sockaddr client_addr[MAX_CLIENTS] = {0}
    SOCKET client_socks[MAX_CLIENTS] = {0}

    client_socks[0] = accept(sock,&client_addr[0],sizeof(client_addr[0]));

    freeaddrinfo(result);

    char msg[512] = {0};
    int len = snprintf(msg,"Hello World %d !",67);
    send(client_socks[0], msg, len, 0);

    char buff[512] = {0};
    recv(client_socks[0],buff,512,0);

    if (rp == NULL) {
        fprintf(stderr, "Could not bind\n");
        exit(EXIT_FAILURE);
    }
}
*/
