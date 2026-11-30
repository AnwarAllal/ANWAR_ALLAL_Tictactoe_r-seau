# Copie src/server.cpp sur la VM (tp2), le compile et redemarre le service tictactoe.
# Le serveur tourne tout le temps sur la VM (service systemd), meme quand ce script est ferme.
# Utilisation : .\serveur.ps1      (Ctrl+C arrete juste l'affichage des logs, pas le serveur)

scp src/server.cpp tp2:~/server.cpp
if ($?) {
    ssh -t tp2 "g++ -Wall -g server.cpp -o server.new -pthread && mv server.new server && sudo systemctl restart tictactoe && echo 'Serveur mis a jour et relance' && journalctl -u tictactoe -f -n 5 -o cat"
}
