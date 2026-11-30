#include "net.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <string.h>

// winsock est dans un fichier a part parce que windows.h et raylib.h
// ont des noms en commun (Rectangle, CloseWindow...) et ca compile pas

static SOCKET sock = INVALID_SOCKET;

bool net_connect(const char* ip, const char* port){
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
        return false;

    struct addrinfo hints;
    struct addrinfo *result, *rp;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    if (getaddrinfo(ip, port, &hints, &result) != 0)
        return false;

    for (rp = result; rp != NULL; rp = rp->ai_next) {
        sock = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
        if (sock == INVALID_SOCKET)
            continue;

        if (connect(sock, rp->ai_addr, (int)rp->ai_addrlen) == 0)
            break;

        closesocket(sock);
        sock = INVALID_SOCKET;
    }
    freeaddrinfo(result);

    if (sock == INVALID_SOCKET)
        return false;

    // non bloquant, sinon recv gele la fenetre en attendant le serveur
    u_long mode = 1;
    ioctlsocket(sock, FIONBIO, &mode);
    return true;
}

// retourne le nb d'octets recus, 0 si rien pour l'instant, -1 si le serveur est parti
int net_recv(char* buff, int size){
    int n = recv(sock, buff, size - 1, 0);
    if (n > 0) {
        buff[n] = '\0';
        return n;
    }
    if (n == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK)
        return 0;
    return -1;
}

void net_send(const char* msg){
    send(sock, msg, (int)strlen(msg), 0);
}

void net_close(){
    if (sock != INVALID_SOCKET)
        closesocket(sock);
    sock = INVALID_SOCKET;
    WSACleanup();
}
