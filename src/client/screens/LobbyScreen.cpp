#include "LobbyScreen.h"
#include "network/NetworkClient.h"
#include "board/Plateau.h"
#include "players/Joueur.h"
#include "players/JoueurIA.h"
#include "players/TableauDeBord.h"
#include "file/file.h"
#include "state/Sauvegarde.h"

#include <SFML/Network.hpp>
#include <algorithm>
#include <iostream>
#include <memory>

namespace screens {

    namespace {

        void centerText(sf::Text& text, sf::Vector2f pos) {
            const sf::FloatRect r = text.getLocalBounds();
            text.setOrigin(r.left + r.width / 2.f, r.top + r.height / 2.f);
            text.setPosition(pos);
        }

    } // namespace

    LobbyScreen::LobbyScreen(render::AppContext& context)
        : Screen(context),
          cx_(context.window.getSize().x / 2.f),
          titre_("Salle d'attente", context.font, 60),
          infoReseau_("", context.font, 26),
          labelPlateau_("", context.font, 28),
          labelIA_("", context.font, 28),
          statut_("", context.font, 24),
          plateauPrec_("<", {cx_ - 300.f, 260.f}, context.font, {60.f, 55.f}),
          plateauSuiv_(">", {cx_ + 300.f, 260.f}, context.font, {60.f, 55.f}),
          iaMoins_("-", {cx_ - 200.f, 330.f}, context.font, {60.f, 55.f}),
          iaPlus_("+",  {cx_ + 200.f, 330.f}, context.font, {60.f, 55.f}),
          btnLancer_("Lancer la partie", {cx_, 740.f}, context.font, {380.f, 65.f}),
          btnRetour_("Quitter le lobby", {cx_, 830.f}, context.font, {320.f, 58.f}) {

        centerText(titre_, {cx_, 110.f});
        statut_.setFillColor(sf::Color(255, 215, 0));

        // Liste des plateaux disponibles
        if (file::file::exists("assets/boards") && file::file::is_directory("assets/boards")) {
            for (const auto& entry : file::file::directory_iterator("assets/boards")) {
                if (entry.is_regular_file() && entry.extension() == ".json") {
                    const std::string stem = entry.stem().string();
                    if (stem.rfind("Docking_Bay", 0) != 0) plateaux_.push_back(stem);
                }
            }
        }
        std::sort(plateaux_.begin(), plateaux_.end());
        if (plateaux_.empty()) plateaux_.push_back("Caroussel");

        const auto it = std::find(plateaux_.begin(), plateaux_.end(), ctx.plateauLobby);
        indexPlateau_ = (it != plateaux_.end()) ? static_cast<std::size_t>(it - plateaux_.begin()) : 0;
        ctx.plateauLobby = plateaux_[indexPlateau_];

        if (ctx.role == render::RoleReseau::HOTE) {
            infoReseau_.setString("IP locale : " + sf::IpAddress::getLocalAddress().toString() + "  |  Port : 53000");
            joueursAffiches_ = construireJoueursFixes();
        } else {
            infoReseau_.setString("Connecte a l'hote - en attente du lancement...");
        }
        refreshInfos();
    }

    std::vector<network::LobbyPlayer> LobbyScreen::construireJoueursFixes() const {
        std::vector<network::LobbyPlayer> fixes;
        fixes.push_back({1, ctx.pseudoLocal, false, 0});
        const int nbDistants = ctx.server ? ctx.server->getConnectedCount() : 0;
        for (int k = 0; k < ctx.nbIALobby; ++k) {
            const int iaId = 2 + nbDistants + k;
            fixes.push_back({iaId, "IA " + std::to_string(k + 1), true, 1});
        }
        return fixes;
    }

    void LobbyScreen::refreshInfos() {
        centerText(infoReseau_, {cx_, 180.f});
        labelPlateau_.setString("Plateau : " + ctx.plateauLobby);
        centerText(labelPlateau_, {cx_, 260.f});
        labelIA_.setString("IA : " + std::to_string(ctx.nbIALobby));
        centerText(labelIA_, {cx_, 330.f});
        centerText(statut_, {cx_, 665.f});
    }

    void LobbyScreen::changerPlateau(int delta) {
        if (plateaux_.empty()) return;
        const int n = static_cast<int>(plateaux_.size());
        indexPlateau_ = static_cast<std::size_t>((static_cast<int>(indexPlateau_) + delta + n) % n);
        ctx.plateauLobby = plateaux_[indexPlateau_];
        refreshInfos();
    }

    void LobbyScreen::changerIA(int delta) {
        const int nbDistants = ctx.server ? ctx.server->getConnectedCount() : 0;
        const int maxIA = std::max(0, network::NetworkServer::MAX_JOUEURS - 1 - nbDistants);
        ctx.nbIALobby = std::clamp(ctx.nbIALobby + delta, 0, maxIA);
        refreshInfos();
    }

    void LobbyScreen::lancerPartieHote() {
        if (ctx.role != render::RoleReseau::HOTE || !ctx.server) return;

        board::Plateau plateau;
        try {
            plateau.loadPlateau(
                file::path("assets/boards/" + ctx.plateauLobby + ".json"),
                static_cast<board::Orientation>(ctx.orientationLobby),
                file::path("assets/boards/" + ctx.dockingBayLobby + ".json")
            );
        } catch (const std::exception& e) {
            statut_.setString(std::string("Erreur plateau : ") + e.what());
            refreshInfos();
            return;
        }

        auto creerJoueur = [&](int id, const std::string& nom, bool estIA, int niv) -> std::shared_ptr<players::Joueur> {
            board::Position pos{0, plateau.getHauteur() - 1};
            board::Orientation dir = board::Orientation::NORD;
            if (auto q = plateau.trouverQuaiDepart(id)) {
                pos = q->pos;
                dir = q->orientation;
            }
            std::shared_ptr<players::Joueur> j;
            if (estIA) {
                j = std::make_shared<players::JoueurIA>(
                    players::TableauDeBord(3),
                    board::Robot(id, pos, dir),
                    static_cast<players::NiveauIA>(niv)
                );
            } else {
                j = std::make_shared<players::Joueur>(players::TableauDeBord(3), board::Robot(id, pos, dir));
            }
            j->setId(id);
            j->setQuaiDepart(id);
            j->setName(nom);
            return j;
        };

        std::vector<std::shared_ptr<players::Joueur>> joueurs;
        // 1. Hote (ID 1)
        joueurs.push_back(creerJoueur(1, ctx.pseudoLocal, false, 0));

        // 2. Clients distants (IDs 2, 3, ...)
        const auto connectes = ctx.server->getConnectedPlayers();
        for (const auto& c : connectes) {
            joueurs.push_back(creerJoueur(c.id, c.nom, false, 0));
        }

        // 3. IA ajoutees dans le lobby (IDs suivants libres)
        int nextId = 2 + static_cast<int>(connectes.size());
        for (int k = 0; k < ctx.nbIALobby && static_cast<int>(joueurs.size()) < network::NetworkServer::MAX_JOUEURS; ++k) {
            joueurs.push_back(creerJoueur(nextId++, "IA " + std::to_string(k + 1), true, 1));
        }

        ctx.engine = engines::GameEngine(std::move(plateau), std::move(joueurs));
        ctx.engine.demarrerNouveauTour();
        ctx.server->startGame(ctx.engine, ctx.plateauLobby, ctx.orientationLobby, ctx.dockingBayLobby);
        ctx.engine.viderEvenements();
        ctx.goTo(ScreenId::PARTIE);
    }

    void LobbyScreen::handleEvent(const sf::Event& event) {
        if (event.type == sf::Event::KeyPressed && event.key.code == sf::Keyboard::Escape) {
            ctx.goTo(ScreenId::TITRE);
            return;
        }

        if (event.type == sf::Event::MouseButtonPressed &&
            event.mouseButton.button == sf::Mouse::Left) {
            const sf::Vector2f p = ctx.window.mapPixelToCoords({event.mouseButton.x, event.mouseButton.y});
            if (btnRetour_.contient(p)) {
                ctx.goTo(ScreenId::TITRE);
                return;
            }
            if (ctx.role == render::RoleReseau::HOTE) {
                if (plateauPrec_.contient(p)) changerPlateau(-1);
                if (plateauSuiv_.contient(p)) changerPlateau(+1);
                if (iaMoins_.contient(p))     changerIA(-1);
                if (iaPlus_.contient(p))      changerIA(+1);
                if (btnLancer_.contient(p))   lancerPartieHote();
            }
        }
    }

    void LobbyScreen::update(float) {
        const sf::Vector2f m = ctx.window.mapPixelToCoords(sf::Mouse::getPosition(ctx.window));
        btnRetour_.setHover(btnRetour_.contient(m));

        if (ctx.role == render::RoleReseau::HOTE && ctx.server) {
            for (Bouton* b : {&plateauPrec_, &plateauSuiv_, &iaMoins_, &iaPlus_, &btnLancer_}) {
                b->setHover(b->contient(m));
            }
            const auto fixes = construireJoueursFixes();
            ctx.server->updateLobby(ctx.plateauLobby, ctx.orientationLobby, ctx.dockingBayLobby, fixes);

            joueursAffiches_ = fixes;
            for (const auto& c : ctx.server->getConnectedPlayers()) {
                joueursAffiches_.push_back(c);
            }
        } else if (ctx.role == render::RoleReseau::CLIENT && ctx.client) {
            if (!ctx.client->isConnected()) {
                statut_.setString("Deconnecte du serveur");
                refreshInfos();
                return;
            }

            for (const auto& msg : ctx.client->pollMessages()) {
                const std::string type = msg.get("type", "").asString();
                if (type == "LOBBY") {
                    ctx.plateauLobby = msg.get("plateau", ctx.plateauLobby).asString();
                    ctx.orientationLobby = msg.get("orientation", ctx.orientationLobby).asInt();
                    ctx.dockingBayLobby = msg.get("docking_bay", ctx.dockingBayLobby).asString();
                    joueursAffiches_.clear();
                    for (const auto& j : msg["joueurs"]) {
                        joueursAffiches_.push_back({
                            j.get("id", 0).asInt(),
                            j.get("nom", "").asString(),
                            j.get("ia", false).asBool(),
                            j.get("niveau_ia", 0).asInt()
                        });
                    }
                    refreshInfos();
                } else if (type == "GAME_START") {
                    const std::string plat = msg.get("plateau", "Caroussel").asString();
                    const int orient = msg.get("orientation", 0).asInt();
                    const std::string bay = msg.get("docking_bay", "Docking_Bay_1").asString();

                    state::GameState gs;
                    gs.plateau.loadPlateau(
                        file::path("assets/boards/" + plat + ".json"),
                        static_cast<board::Orientation>(orient),
                        file::path("assets/boards/" + bay + ".json")
                    );
                    ctx.engine = engines::GameEngine(std::move(gs));
                    ctx.goTo(ScreenId::PARTIE);
                    return;
                } else if (type == "STATE") {
                    state::GameState vue = ctx.engine.getGameState();
                    bool dummy = false;
                    if (state::Sauvegarde::etatFromJson(msg["etat"], vue, dummy)) {
                        ctx.engine.setGameState(std::move(vue));
                    }
                } else if (type == "ERROR") {
                    statut_.setString(msg.get("message", "Erreur").asString());
                    refreshInfos();
                }
            }
        }
    }

    void LobbyScreen::draw(sf::RenderWindow& window) {
        window.draw(titre_);
        window.draw(infoReseau_);
        window.draw(labelPlateau_);

        if (ctx.role == render::RoleReseau::HOTE) {
            window.draw(labelIA_);
            for (const Bouton* b : {&plateauPrec_, &plateauSuiv_, &iaMoins_, &iaPlus_, &btnLancer_}) {
                b->draw(window);
            }
        }

        // Liste des joueurs connectes
        float y = 400.f;
        for (const auto& j : joueursAffiches_) {
            sf::Text t;
            t.setFont(ctx.font);
            t.setCharacterSize(26);
            t.setFillColor(j.estIA ? sf::Color(160, 210, 255) : sf::Color::White);
            std::string txt = "- " + j.nom + (j.estIA ? " [IA]" : "") + (j.id == 1 ? " [Hote]" : "");
            t.setString(txt);
            centerText(t, {cx_, y});
            window.draw(t);
            y += 38.f;
        }

        window.draw(statut_);
        btnRetour_.draw(window);
    }

    std::string LobbyScreen::backgroundPath() const {
        return "assets/background/Conf.jpg";
    }

} // namespace screens