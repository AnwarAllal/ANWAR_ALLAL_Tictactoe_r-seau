#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>

#include <string>
#include <thread>
#include <mutex>
#include <chrono>

typedef int SOCKET;

#define PORT "6969"
#define MAX_GAMES 4

enum GameState { FREE, WAITING, PLAYING };

struct Game {
    GameState state = FREE;
    SOCKET players[2];
    std::string inbox[2];   // ce qu'on a recu de chaque joueur mais pas encore lu
    char board[9];
    int turn;               // 0 ou 1 : le joueur qui doit jouer
};

Game games[MAX_GAMES];
std::mutex games_mutex;     // le main et les threads touchent a games[] en meme temps

void send_msg(SOCKET sock, const std::string& msg){
    std::string line = msg + "\n";
    send(sock, line.c_str(), line.size(), 0);
}

// 1 = une ligne complete dans line, 0 = rien pour l'instant, -1 = le joueur est parti
int read_line(SOCKET sock, std::string& inbox, std::string& line){
    char buff[256];
    int n = recv(sock, buff, sizeof(buff), 0);
    if (n == 0)
        return -1;
    if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK)
        return -1;
    if (n > 0)
        inbox.append(buff, n);

    size_t pos = inbox.find('\n');
    if (pos == std::string::npos)
        return 0;

    line = inbox.substr(0, pos);
    inbox.erase(0, pos + 1);
    if (!line.empty() && line.back() == '\r')
        line.pop_back();
    return 1;
}

// meme format que ParseBoard du client, avec | a la place des \n
std::string board_text(const char* board){
    std::string text;
    for (int i = 0; i < 9; i++) {
        text += board[i];
        text += ';';
        if (i == 2 || i == 5)
            text += '|';
    }
    return text;
}

// 'x' ou 'o' si quelqu'un gagne, 'd' si match nul, 0 si la partie continue
char check_winner(const char* b){
    const int lines[8][3] = {
        {0,1,2}, {3,4,5}, {6,7,8},
        {0,3,6}, {1,4,7}, {2,5,8},
        {0,4,8}, {2,4,6}
    };
    for (int i = 0; i < 8; i++) {
        char c = b[lines[i][0]];
        if (c != ' ' && c == b[lines[i][1]] && c == b[lines[i][2]])
            return c;
    }
    for (int i = 0; i < 9; i++)
        if (b[i] == ' ')
            return 0;
    return 'd';
}

bool still_connected(SOCKET sock){
    char c;
    int n = recv(sock, &c, 1, MSG_PEEK);
    if (n == 0)
        return false;
    if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK)
        return false;
    return true;
}

// un thread par partie
void game_thread(int id){
    Game& g = games[id];
    const char marks[2] = { 'x', 'o' };
    int first = 0;
    bool running = true;

    printf("[partie %d] debut\n", id);

    while (running) {
        memset(g.board, ' ', sizeof(g.board));
        g.turn = first;
        send_msg(g.players[0], "START X");
        send_msg(g.players[1], "START O");
        send_msg(g.players[0], "BOARD " + board_text(g.board));
        send_msg(g.players[1], "BOARD " + board_text(g.board));
        send_msg(g.players[g.turn], "TURN");

        bool round_over = false;
        while (running && !round_over) {
            for (int p = 0; p < 2 && running && !round_over; p++) {
                std::string line;
                int r = read_line(g.players[p], g.inbox[p], line);

                if (r < 0 || line == "QUIT") {
                    printf("[partie %d] le joueur %d est parti\n", id, p);
                    send_msg(g.players[1 - p], "LEFT");
                    running = false;
                }
                else if (r == 1 && line.rfind("MOVE ", 0) == 0) {
                    int cell = atoi(line.c_str() + 5);

                    if (p != g.turn) {
                        send_msg(g.players[p], "ERROR Ce n'est pas ton tour !");
                    }
                    else if (cell < 0 || cell > 8 || g.board[cell] != ' ') {
                        send_msg(g.players[p], "ERROR Case deja prise");
                    }
                    else {
                        g.board[cell] = marks[p];
                        send_msg(g.players[0], "BOARD " + board_text(g.board));
                        send_msg(g.players[1], "BOARD " + board_text(g.board));

                        char w = check_winner(g.board);
                        if (w == 'd') {
                            send_msg(g.players[0], "END Match nul");
                            send_msg(g.players[1], "END Match nul");
                            round_over = true;
                        }
                        else if (w != 0) {
                            send_msg(g.players[p], "END Tu as gagne !");
                            send_msg(g.players[1 - p], "END Tu as perdu...");
                            round_over = true;
                        }
                        else {
                            g.turn = 1 - g.turn;
                            send_msg(g.players[g.turn], "TURN");
                        }
                    }
                }
            }
            // demande du prof : on dort un peu pour pas utiliser 100% du cpu
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }

        // fin de la manche : les deux doivent dire REMATCH pour rejouer
        bool wants_rematch[2] = { false, false };
        while (running && !(wants_rematch[0] && wants_rematch[1])) {
            for (int p = 0; p < 2 && running; p++) {
                std::string line;
                int r = read_line(g.players[p], g.inbox[p], line);

                if (r < 0 || line == "QUIT") {
                    printf("[partie %d] le joueur %d est parti\n", id, p);
                    send_msg(g.players[1 - p], "LEFT");
                    running = false;
                }
                else if (r == 1 && line == "REMATCH") {
                    wants_rematch[p] = true;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }

        if (running)
            printf("[partie %d] rematch\n", id);
        first = 1 - first;  // l'autre commence au rematch
    }

    close(g.players[0]);
    close(g.players[1]);

    std::lock_guard<std::mutex> lock(games_mutex);
    g.state = FREE;
    printf("[partie %d] terminee, place libre\n", id);
}

int main(void){
    // sinon send() sur un joueur deconnecte fait planter tout le serveur
    signal(SIGPIPE, SIG_IGN);

    struct addrinfo hints;
    struct addrinfo *result;
    struct addrinfo *rp;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family   = AF_UNSPEC;   // ipv4 ou ipv6
    hints.ai_socktype = SOCK_STREAM; // tcp
    hints.ai_flags    = AI_PASSIVE;

    if (getaddrinfo(NULL, PORT, &hints, &result) != 0) {
        fprintf(stderr, "Erreur getaddrinfo\n");
        exit(EXIT_FAILURE);
    }

    // on essaie chaque adresse jusqu'a ce que le bind marche
    SOCKET server_sock = -1;

    for (rp = result; rp != NULL; rp = rp->ai_next) {
        server_sock = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
        if (server_sock == -1)
            continue;

        // sinon faut attendre avant de pouvoir relancer le serveur
        int opt = 1;
        setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        if (bind(server_sock, rp->ai_addr, rp->ai_addrlen) == 0)
            break;

        close(server_sock);
    }

    if (rp == NULL) {
        fprintf(stderr, "Impossible de faire le bind sur le port %s\n", PORT);
        exit(EXIT_FAILURE);
    }
    freeaddrinfo(result);

    listen(server_sock, SOMAXCONN);
    printf("Serveur en ecoute sur le port %s\n", PORT);

    // le main fait juste accept en boucle, les parties tournent dans leurs threads
    while (true) {
        SOCKET client_sock = accept(server_sock, NULL, NULL);
        if (client_sock == -1)
            continue;

        // non bloquant pour que le thread puisse ecouter les 2 joueurs en meme temps
        fcntl(client_sock, F_SETFL, fcntl(client_sock, F_GETFL, 0) | O_NONBLOCK);

        std::lock_guard<std::mutex> lock(games_mutex);
        int slot = -1;

        // une partie attend deja un 2e joueur ?
        for (int i = 0; i < MAX_GAMES; i++) {
            if (games[i].state != WAITING)
                continue;
            if (!still_connected(games[i].players[0])) {
                close(games[i].players[0]);
                games[i].state = FREE;
                continue;
            }
            slot = i;
            break;
        }

        if (slot != -1) {
            games[slot].players[1] = client_sock;
            games[slot].inbox[1].clear();
            games[slot].state = PLAYING;
            printf("Joueur 2 dans la partie %d\n", slot);
            std::thread(game_thread, slot).detach();
            continue;
        }

        // sinon une place libre ?
        for (int i = 0; i < MAX_GAMES; i++) {
            if (games[i].state == FREE) {
                slot = i;
                break;
            }
        }

        if (slot != -1) {
            games[slot].players[0] = client_sock;
            games[slot].inbox[0].clear();
            games[slot].state = WAITING;
            send_msg(client_sock, "WAIT");
            printf("Joueur 1 dans la partie %d, attend un adversaire\n", slot);
        }
        else {
            send_msg(client_sock, "FULL");
            close(client_sock);
            printf("Serveur plein, client refuse\n");
        }
    }

    close(server_sock);
    return 0;
}
