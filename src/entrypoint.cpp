#include "entrypoint.h"
#include "raylib.h"
#include "net.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <string>
#include <vector>

constexpr int WINDOW_WIDTH = 600;
constexpr int WINDOW_HEIGHT = 600;
constexpr int BOARD_SIZE = 3;
constexpr int CELL_SIZE = 160;
constexpr int BOARD_X = (WINDOW_WIDTH - BOARD_SIZE * CELL_SIZE) / 2;
constexpr int BOARD_Y = (WINDOW_HEIGHT - BOARD_SIZE * CELL_SIZE) / 2;
#define SERVER_IP "170.9.36.12"
#define SERVER_PORT "6969"
std::string player = "X";// X or O depending on what the server decides 
std::string Trim(const std::string& text)
{
    auto first = std::find_if_not(text.begin(), text.end(),
        [](unsigned char c) { return std::isspace(c); });
    auto last = std::find_if_not(text.rbegin(), text.rend(),
        [](unsigned char c) { return std::isspace(c); }).base();

    if (first >= last) return {};
    return std::string(first, last);
}

std::vector<std::vector<char>> ParseBoard(const std::string& text)
{
    std::vector<std::vector<char>> board;
    std::istringstream lines(text);
    std::string line;

    while (std::getline(lines, line) && board.size() < BOARD_SIZE)
    {
        std::vector<char> row;
        std::stringstream cells(line);
        std::string cell;

        while (std::getline(cells, cell, ';') && row.size() < BOARD_SIZE)
        {
            cell = Trim(cell);
            row.push_back(cell.empty() ? ' ' : cell[0]);
        }

        while (row.size() < BOARD_SIZE)
            row.push_back(' ');

        board.push_back(row);
    }

    while (board.size() < BOARD_SIZE)
        board.push_back(std::vector<char>(BOARD_SIZE, ' '));

    return board;
}

void DrawX(int centerX, int centerY)
{
    constexpr int halfMark = 45;

    DrawLineEx(
        { float(centerX - halfMark), float(centerY - halfMark) },
        { float(centerX + halfMark), float(centerY + halfMark) },
        8, RED);

    DrawLineEx(
        { float(centerX + halfMark), float(centerY - halfMark) },
        { float(centerX - halfMark), float(centerY + halfMark) },
        8, RED);
}

void DrawO(int centerX, int centerY)
{
    constexpr float radius = 45;

    DrawCircleLines(centerX, centerY, radius, BLUE);
    DrawCircleLines(centerX, centerY, radius - 1, BLUE);
}

void DrawBoard(int bx , int by){
    for (int i = 1; i < BOARD_SIZE; ++i){
        int x = bx + i * CELL_SIZE;
        int y = by + i * CELL_SIZE;

        DrawLine(x, by, x, by + BOARD_SIZE * CELL_SIZE, DARKGRAY);
        DrawLine(bx, y, bx + BOARD_SIZE * CELL_SIZE, y, DARKGRAY);
    }
}
const std::string EMPTY_BOARD =
    " ; ; ;\n"
    " ; ; ;\n"
    " ; ; ;";

std::string input = EMPTY_BOARD;    // la grille recue du serveur
std::string inbox;                  // ce qu'on a recu mais pas encore traite
std::string status;                 // message en bas de l'ecran
std::string hint;                   // les touches possibles
std::string error_msg;
float error_time = 0;               // combien de temps on affiche l'erreur
bool connected = false;
bool started = false;               // on a recu START
bool game_over = false;
bool need_reconnect = false;        // si R doit refaire une connexion au lieu d'un rematch

void connect_to_server(){
    net_close();
    inbox.clear();
    input = EMPTY_BOARD;
    started = false;
    game_over = false;
    need_reconnect = false;
    hint = "";

    connected = net_connect(SERVER_IP, SERVER_PORT);
    if (connected) {
        status = "Connexion au serveur...";
    } else {
        status = "Impossible de se connecter au serveur";
        hint = "R = reessayer";
        game_over = true;
        need_reconnect = true;
    }
}

void disconnect(const std::string& msg){
    net_close();
    connected = false;
    game_over = true;
    need_reconnect = true;
    status = msg;
    hint = "R = nouvelle partie   Q = quitter";
}

// un message = une ligne envoyee par le serveur
void handle_message(const std::string& msg){
    if (msg == "WAIT") {
        status = "En attente d'un autre joueur...";
    }
    else if (msg == "FULL") {
        disconnect("Serveur plein (4 parties en cours)");
    }
    else if (msg.rfind("START ", 0) == 0) {
        player = msg.substr(6);
        started = true;
        game_over = false;
        hint = "";
        status = "La partie commence !";
    }
    else if (msg.rfind("BOARD ", 0) == 0) {
        input = msg.substr(6);
        std::replace(input.begin(), input.end(), '|', '\n');
        status = "Tour de l'adversaire";
    }
    else if (msg == "TURN") {
        status = "C'est ton tour !";
    }
    else if (msg.rfind("ERROR ", 0) == 0) {
        error_msg = msg.substr(6);
        error_time = 2.0f;
    }
    else if (msg.rfind("END ", 0) == 0) {
        game_over = true;
        status = msg.substr(4);
        hint = "R = rejouer   Q = quitter";
    }
    else if (msg == "LEFT") {
        disconnect("L'adversaire a quitte la partie");
    }
}

int raylib_start(void){

    InitWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "Tic-Tac-Toe");
    SetTargetFPS(60);

    connect_to_server();

    while (!WindowShouldClose())
    {
        // on lit ce que le serveur a envoye
        if (connected) {
            char buff[512];
            int n;
            while ((n = net_recv(buff, sizeof(buff))) > 0)
                inbox += buff;

            size_t pos;
            while (connected && (pos = inbox.find('\n')) != std::string::npos) {
                handle_message(inbox.substr(0, pos));
                inbox.erase(0, pos + 1);
            }

            if (n < 0 && connected)
                disconnect("Deconnecte du serveur");
        }

        // clic sur une case : on envoie juste le coup, c'est le serveur qui decide si c'est valide
        if (connected && started && !game_over && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            Vector2 mouse = GetMousePosition();
            if (mouse.x >= BOARD_X && mouse.y >= BOARD_Y) {
                int col = (mouse.x - BOARD_X) / CELL_SIZE;
                int row = (mouse.y - BOARD_Y) / CELL_SIZE;
                if (col < BOARD_SIZE && row < BOARD_SIZE) {
                    std::string move = "MOVE " + std::to_string(row * BOARD_SIZE + col) + "\n";
                    net_send(move.c_str());
                }
            }
        }

        // fin de partie : R pour rejouer, Q pour quitter
        if (game_over && IsKeyPressed(KEY_R)) {
            if (need_reconnect) {
                connect_to_server();
            } else {
                net_send("REMATCH\n");
                status = "En attente de l'adversaire pour rejouer...";
                hint = "";
            }
        }
        if (game_over && IsKeyPressed(KEY_Q)) {
            if (connected)
                net_send("QUIT\n");
            break;
        }

        // dessin
        const auto board = ParseBoard(input);

        std::string Player = "Playing as: " + player;
        BeginDrawing();
        ClearBackground(RAYWHITE);
        if (started)
            DrawText(Player.c_str(), 0, 0, CELL_SIZE / BOARD_SIZE, player == "X" ? RED : BLUE);

        DrawBoard(BOARD_X,BOARD_Y);

        for (int row = 0; row < BOARD_SIZE; ++row)
        {
            for (int col = 0; col < BOARD_SIZE; ++col)
            {
                int centerX = BOARD_X + col * CELL_SIZE + CELL_SIZE / 2;
                int centerY = BOARD_Y + row * CELL_SIZE + CELL_SIZE / 2;

                if (board[row][col] == 'x' || board[row][col] == 'X')
                    DrawX(centerX, centerY);
                else if (board[row][col] == 'o' || board[row][col] == 'O')
                    DrawO(centerX, centerY);
            }
        }

        DrawText(status.c_str(), 10, WINDOW_HEIGHT - 55, 20, DARKGRAY);

        if (error_time > 0) {
            DrawText(error_msg.c_str(), 10, WINDOW_HEIGHT - 30, 20, RED);
            error_time -= GetFrameTime();
        } else {
            DrawText(hint.c_str(), 10, WINDOW_HEIGHT - 30, 20, GRAY);
        }

        EndDrawing();
    }

    net_close();
    CloseWindow();
    return 0;
}
