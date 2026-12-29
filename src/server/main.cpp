#include "network/NetworkServer.h"
#include "engines/GameEngine.h"
#include "board/Plateau.h"
#include "players/Joueur.h"
#include "players/JoueurIA.h"
#include "players/TableauDeBord.h"
#include "file/path.h"

#include <SFML/System.hpp>
#include <iostream>
#include <memory>
#include <string>
#include <sys/select.h>
#include <unistd.h>
#include <vector>

namespace {
bool entreeAppuyee() {
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(STDIN_FILENO, &fds);
    timeval tv{0, 0};
    return select(STDIN_FILENO + 1, &fds, nullptr, nullptr, &tv) > 0;
}
} // namespace

int main(int argc, char* argv[]) {
    unsigned short port = network::NetworkServer::DEFAULT_PORT;
    std::string plateauNom = "Caroussel";
    int orientInt = 0;
    std::string dockingBay = "Docking_Bay_1";

    if (argc > 1) port = static_cast<unsigned short>(std::stoi(argv[1]));
    if (argc > 2) plateauNom = argv[2];
    if (argc > 3) orientInt = std::stoi(argv[3]);
    if (argc > 4) dockingBay = argv[4];

    network::NetworkServer server;
    if (!server.start(port)) return 1;

    std::cout << "En attente de joueurs... Appuyez sur ENTREE pour lancer la partie.\n";
    std::vector<network::LobbyPlayer> fixes;

    while (!entreeAppuyee()) {
        server.updateLobby(plateauNom, orientInt, dockingBay, fixes);
        sf::sleep(sf::milliseconds(50));
    }
    std::string dummy;
    std::getline(std::cin, dummy);

    auto connectes = server.getConnectedPlayers();
    if (connectes.empty()) {
        std::cout << "Aucun joueur connecte, arret du serveur.\n";
        return 0;
    }

    board::Plateau plateau;
    plateau.loadPlateau(
        file::path("assets/boards/" + plateauNom + ".json"),
        static_cast<board::Orientation>(orientInt),
        file::path("assets/boards/" + dockingBay + ".json")
    );

    std::vector<std::shared_ptr<players::Joueur>> joueurs;
    for (const auto& lp : connectes) {
        board::Position pos{0, plateau.getHauteur() - 1};
        board::Orientation dir = board::Orientation::NORD;
        if (auto q = plateau.trouverQuaiDepart(lp.id)) {
            pos = q->pos;
            dir = q->orientation;
        }
        auto j = std::make_shared<players::Joueur>(players::TableauDeBord(3), board::Robot(lp.id, pos, dir));
        j->setId(lp.id);
        j->setQuaiDepart(lp.id);
        j->setName(lp.nom);
        joueurs.push_back(std::move(j));
    }

    engines::GameEngine engine(std::move(plateau), std::move(joueurs));
    engine.demarrerNouveauTour();
    server.startGame(engine, plateauNom, orientInt, dockingBay);

    sf::Clock clock;
    float stepTimer = 0.f;

    while (engine.getGameState().etatTour != state::EtatTour::PARTIE_TERMINEE) {
        const float dt = clock.restart().asSeconds();
        bool changed = server.updateGame(engine);

        const auto& st = engine.getGameState();
        // Executer les IA si presentes
        for (const auto& j : st.joueurs) {
            if (!j || !j->estIA()) continue;
            if (st.etatTour == state::EtatTour::PROGRAMMATION && j->peutProgrammer() && !j->aValideProgrammation) {
                changed |= engine.soumettreProgrammation(j->getId(), j->choisirProgrammation(st.plateau));
            } else if (st.etatTour == state::EtatTour::DECLARATION_HORS_TENSION && j->peutProgrammer() && !j->aDeclareHorsTension) {
                changed |= engine.declarerHorsTension(j->getId(), j->choisirHorsTension());
            } else if (st.etatTour == state::EtatTour::MAINTIEN_HORS_TENSION && !j->aReponduMaintienHorsTension) {
                changed |= engine.repondreMaintienHorsTension(j->getId(), j->choisirMaintienHorsTension());
            }
        }

        if (!engine.estEnAttenteActionJoueur()) {
            stepTimer += dt;
            const float delai = (st.etatTour == state::EtatTour::EXECUTION_PHASES) ? 0.5f : 0.15f;
            if (stepTimer >= delai) {
                stepTimer = 0.f;
                engine.executerEtapeSuivante();
                changed = true;
            }
        }

        if (changed) {
            server.broadcastState(engine);
            engine.viderEvenements();
        }
        sf::sleep(sf::milliseconds(20));
    }

    server.broadcastState(engine);
    std::cout << "Partie terminee ! Vainqueur : " << engine.getGameState().idGagnant << "\n";
    return 0;
}