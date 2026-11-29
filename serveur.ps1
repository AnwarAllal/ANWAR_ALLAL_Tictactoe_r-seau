# Copie src/server.cpp sur la VM Linux (tp2), le compile et le lance.
# Utilisation : .\serveur.ps1      (Ctrl+C pour arreter le serveur)

scp src/server.cpp tp2:~/server.cpp
if ($?) {
    ssh -t tp2 "g++ -Wall -g server.cpp -o server -pthread && ./server"
}
