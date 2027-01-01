#include "NetworkClient.h"

#include <iostream>
#include <memory>

namespace network {

    NetworkClient::NetworkClient() = default;

    NetworkClient::~NetworkClient() {
        disconnect();
    }

    bool NetworkClient::connect(const std::string& ip, unsigned short port, const std::string& nom) {
        disconnect();

        socket_.setBlocking(true);
        if (socket_.connect(ip, port, sf::seconds(3.f)) != sf::Socket::Done) {
            std::cerr << "[Client] Connexion impossible a " << ip << ":" << port << std::endl;
            return false;
        }
        socket_.setBlocking(false);
        connected_ = true;

        Json::Value join(Json::objectValue);
        join["type"] = "JOIN";
        join["nom"] = nom;
        return sendJson(join);
    }

    void NetworkClient::disconnect() {
        if (connected_) {
            socket_.disconnect();
        }
        connected_ = false;
        myPlayerId_ = -1;
    }

    bool NetworkClient::isConnected() const {
        return connected_;
    }

    int NetworkClient::getMyPlayerId() const {
        return myPlayerId_;
    }

    bool NetworkClient::sendJson(const Json::Value& msg) {
        if (!connected_) return false;
        Json::StreamWriterBuilder wb;
        wb["indentation"] = "";
        const std::string payload = Json::writeString(wb, msg);
        sf::Packet pkt;
        pkt << payload;
        return socket_.send(pkt) == sf::Socket::Done;
    }

    std::vector<Json::Value> NetworkClient::pollMessages() {
        std::vector<Json::Value> messages;
        if (!connected_) return messages;

        sf::Packet pkt;
        sf::Socket::Status status;
        while ((status = socket_.receive(pkt)) == sf::Socket::Done) {
            std::string payload;
            if (!(pkt >> payload)) continue;

            Json::Value root;
            Json::CharReaderBuilder rb;
            std::string errs;
            std::unique_ptr<Json::CharReader> reader(rb.newCharReader());
            if (!reader->parse(payload.data(), payload.data() + payload.size(), &root, &errs)) {
                continue;
            }

            if (root.get("type", "").asString() == "WELCOME") {
                myPlayerId_ = root.get("playerId", -1).asInt();
            }
            messages.push_back(std::move(root));
            pkt.clear();
        }

        if (status == sf::Socket::Disconnected) {
            std::cout << "[Client] Deconnecte du serveur\n";
            connected_ = false;
        }
        return messages;
    }

    bool NetworkClient::sendSubmitProg(const std::array<int, 5>& indices) {
        Json::Value msg(Json::objectValue);
        msg["type"] = "SUBMIT_PROG";
        Json::Value arr(Json::arrayValue);
        for (int idx : indices) arr.append(idx);
        msg["indices"] = arr;
        return sendJson(msg);
    }

    bool NetworkClient::sendDeclareHT(bool actif) {
        Json::Value msg(Json::objectValue);
        msg["type"] = "DECLARE_HT";
        msg["actif"] = actif;
        return sendJson(msg);
    }

    bool NetworkClient::sendMaintainHT(bool rester) {
        Json::Value msg(Json::objectValue);
        msg["type"] = "MAINTAIN_HT";
        msg["rester"] = rester;
        return sendJson(msg);
    }

    bool NetworkClient::sendChooseRespawn(board::Position pos, board::Orientation dir, bool ht) {
        Json::Value msg(Json::objectValue);
        msg["type"] = "CHOOSE_RESPAWN";
        msg["x"] = pos.PosX;
        msg["y"] = pos.PosY;
        msg["dir"] = static_cast<int>(dir);
        msg["ht"] = ht;
        return sendJson(msg);
    }

} // namespace network