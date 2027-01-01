#include "NetworkServer.h"
#include "state/Sauvegarde.h"

#include <array>
#include <iostream>

namespace network {

    namespace {

        Json::Value evenementsToJson(const std::vector<state::EvenementJeu>& evenements) {
            Json::Value arr(Json::arrayValue);
            for (const auto& ev : evenements) {
                const auto& [type, idJoueur, depart, arrivee, dir, valeur] = ev;
                Json::Value o(Json::objectValue);
                o["type"] = static_cast<int>(type);
                o["joueur"] = idJoueur;
                o["depart_x"] = depart.PosX;
                o["depart_y"] = depart.PosY;
                o["arrivee_x"] = arrivee.PosX;
                o["arrivee_y"] = arrivee.PosY;
                o["direction"] = static_cast<int>(dir);
                o["valeur"] = valeur;
                arr.append(o);
            }
            return arr;
        }

    } // namespace

    NetworkServer::NetworkServer() = default;

    NetworkServer::~NetworkServer() {
        stop();
    }

    bool NetworkServer::start(unsigned short port) {
        stop();
        listener_.setBlocking(false);
        if (listener_.listen(port) != sf::Socket::Done) {
            std::cerr << "[Serveur] Impossible d'ecouter sur le port " << port << std::endl;
            return false;
        }
        running_ = true;
        gameStarted_ = false;
        nextPlayerId_ = 2;
        std::cout << "[Serveur] En ecoute sur le port " << port
                  << " (IP locale : " << sf::IpAddress::getLocalAddress().toString() << ")\n";
        return true;
    }

    void NetworkServer::stop() {
        for (auto& c : clients_) {
            if (c.socket) c.socket->disconnect();
        }
        clients_.clear();
        listener_.close();
        running_ = false;
        gameStarted_ = false;
    }

    bool NetworkServer::isRunning() const {
        return running_;
    }

    bool NetworkServer::sendJson(sf::TcpSocket& sock, const Json::Value& msg) {
        Json::StreamWriterBuilder wb;
        wb["indentation"] = "";
        const std::string payload = Json::writeString(wb, msg);
        sf::Packet pkt;
        pkt << payload;
        return sock.send(pkt) == sf::Socket::Done;
    }

    bool NetworkServer::receiveJson(sf::TcpSocket& sock, Json::Value& out, sf::Socket::Status& status) {
        sf::Packet pkt;
        status = sock.receive(pkt);
        if (status != sf::Socket::Done) return false;

        std::string payload;
        if (!(pkt >> payload)) return false;

        Json::CharReaderBuilder rb;
        std::string errs;
        std::unique_ptr<Json::CharReader> reader(rb.newCharReader());
        return reader->parse(payload.data(), payload.data() + payload.size(), &out, &errs);
    }

    void NetworkServer::acceptPendingClients(const std::string& plateau,
                                             int orientation,
                                             const std::string& dockingBay,
                                             const std::vector<LobbyPlayer>& joueursFixes) {
        while (running_ && !gameStarted_) {
            auto sock = std::make_unique<sf::TcpSocket>();
            if (listener_.accept(*sock) != sf::Socket::Done) break;

            sock->setBlocking(false);
            const int total = static_cast<int>(joueursFixes.size()) + getConnectedCount();
            if (total >= MAX_JOUEURS) {
                Json::Value err(Json::objectValue);
                err["type"] = "ERROR";
                err["message"] = "Partie pleine (max 8 joueurs)";
                sendJson(*sock, err);
                sock->disconnect();
                continue;
            }

            ClientConn c;
            c.socket = std::move(sock);
            c.playerId = nextPlayerId_++;
            c.nom = "Joueur " + std::to_string(c.playerId);
            clients_.push_back(std::move(c));

            (void)plateau; (void)orientation; (void)dockingBay;
        }
    }

    bool NetworkServer::updateLobby(const std::string& plateau,
                                    int orientation,
                                    const std::string& dockingBay,
                                    const std::vector<LobbyPlayer>& joueursFixes) {
        if (!running_ || gameStarted_) return false;

        bool changed = false;
        acceptPendingClients(plateau, orientation, dockingBay, joueursFixes);

        for (auto& c : clients_) {
            if (!c.connected || !c.socket) continue;

            Json::Value msg;
            sf::Socket::Status status;
            while (receiveJson(*c.socket, msg, status)) {
                if (msg.get("type", "").asString() == "JOIN") {
                    c.nom = msg.get("nom", c.nom).asString();
                    c.joined = true;
                    changed = true;

                    Json::Value welcome(Json::objectValue);
                    welcome["type"] = "WELCOME";
                    welcome["playerId"] = c.playerId;
                    sendJson(*c.socket, welcome);
                    std::cout << "[Serveur] " << c.nom << " connecte (id=" << c.playerId << ")\n";
                }
            }
            if (status == sf::Socket::Disconnected) {
                c.connected = false;
                changed = true;
                std::cout << "[Serveur] " << c.nom << " deconnecte du lobby\n";
            }
        }

        if (changed) {
            broadcastLobby(plateau, orientation, dockingBay, joueursFixes);
        }
        return changed;
    }

    void NetworkServer::broadcastLobby(const std::string& plateau,
                                       int orientation,
                                       const std::string& dockingBay,
                                       const std::vector<LobbyPlayer>& joueursFixes) {
        Json::Value msg(Json::objectValue);
        msg["type"] = "LOBBY";
        msg["plateau"] = plateau;
        msg["orientation"] = orientation;
        msg["docking_bay"] = dockingBay;

        Json::Value arr(Json::arrayValue);
        for (const auto& p : joueursFixes) {
            Json::Value o(Json::objectValue);
            o["id"] = p.id;
            o["nom"] = p.nom;
            o["ia"] = p.estIA;
            o["niveau_ia"] = p.niveauIA;
            arr.append(o);
        }
        for (const auto& c : clients_) {
            if (!c.connected || !c.joined) continue;
            Json::Value o(Json::objectValue);
            o["id"] = c.playerId;
            o["nom"] = c.nom;
            o["ia"] = false;
            o["niveau_ia"] = 0;
            arr.append(o);
        }
        msg["joueurs"] = arr;

        for (auto& c : clients_) {
            if (c.connected && c.socket) sendJson(*c.socket, msg);
        }
    }

    void NetworkServer::startGame(engines::GameEngine& engine,
                                  const std::string& plateau,
                                  int orientation,
                                  const std::string& dockingBay) {
        gameStarted_ = true;

        Json::Value msg(Json::objectValue);
        msg["type"] = "GAME_START";
        msg["plateau"] = plateau;
        msg["orientation"] = orientation;
        msg["docking_bay"] = dockingBay;

        for (auto& c : clients_) {
            if (c.connected && c.socket) sendJson(*c.socket, msg);
        }
        broadcastState(engine);
    }

    void NetworkServer::handleDisconnectInGame(engines::GameEngine& engine, ClientConn& c) {
        const auto etat = engine.getGameState().etatTour;
        if (etat == state::EtatTour::PROGRAMMATION) {
            engine.completerProgrammationAleatoire(c.playerId);
        } else if (etat == state::EtatTour::DECLARATION_HORS_TENSION) {
            engine.declarerHorsTension(c.playerId, false);
        } else if (etat == state::EtatTour::MAINTIEN_HORS_TENSION) {
            engine.repondreMaintienHorsTension(c.playerId, false);
        }
    }

    bool NetworkServer::updateGame(engines::GameEngine& engine) {
        if (!running_) return false;
        bool changed = false;

        for (auto& c : clients_) {
            if (!c.connected || !c.socket) {
                // Evite de bloquer la partie si un client s'est deconnecte
                handleDisconnectInGame(engine, c);
                continue;
            }

            Json::Value msg;
            sf::Socket::Status status;
            while (receiveJson(*c.socket, msg, status)) {
                const std::string type = msg.get("type", "").asString();
                // On utilise toujours c.playerId (jamais un id envoye par le client)
                if (type == "SUBMIT_PROG" && msg["indices"].isArray() && msg["indices"].size() == 5) {
                    std::array<int, 5> indices{-1, -1, -1, -1, -1};
                    for (Json::ArrayIndex i = 0; i < 5; ++i) {
                        indices[i] = msg["indices"][i].asInt();
                    }
                    if (engine.soumettreProgrammation(c.playerId, indices)) changed = true;
                } else if (type == "DECLARE_HT") {
                    if (engine.declarerHorsTension(c.playerId, msg.get("actif", false).asBool())) changed = true;
                } else if (type == "MAINTAIN_HT") {
                    if (engine.repondreMaintienHorsTension(c.playerId, msg.get("rester", false).asBool())) changed = true;
                } else if (type == "CHOOSE_RESPAWN") {
                    board::Position pos{msg.get("x", 0).asInt(), msg.get("y", 0).asInt()};
                    auto dir = static_cast<board::Orientation>(msg.get("dir", 0).asInt());
                    bool ht = msg.get("ht", false).asBool();
                    if (engine.choisirRespawn(c.playerId, pos, dir, ht)) changed = true;
                }
            }

            if (status == sf::Socket::Disconnected) {
                c.connected = false;
                changed = true;
                std::cout << "[Serveur] Client " << c.nom << " (id=" << c.playerId << ") deconnecte\n";
                handleDisconnectInGame(engine, c);
            }
        }
        return changed;
    }

    void NetworkServer::broadcastState(engines::GameEngine& engine) {
        const Json::Value evts = evenementsToJson(engine.getEvenements());

        for (auto& c : clients_) {
            if (!c.connected || !c.socket) continue;

            state::GameState vue = engine.getVuePourJoueur(c.playerId);
            Json::Value msg(Json::objectValue);
            msg["type"] = "STATE";
            msg["etat"] = state::Sauvegarde::etatToJson(vue, false);
            msg["evenements"] = evts;
            sendJson(*c.socket, msg);
        }
    }

    std::vector<LobbyPlayer> NetworkServer::getConnectedPlayers() const {
        std::vector<LobbyPlayer> res;
        for (const auto& c : clients_) {
            if (c.connected && c.joined) {
                res.push_back({c.playerId, c.nom, false, 0});
            }
        }
        return res;
    }

    int NetworkServer::getConnectedCount() const {
        int count = 0;
        for (const auto& c : clients_) {
            if (c.connected) ++count;
        }
        return count;
    }

} // namespace network