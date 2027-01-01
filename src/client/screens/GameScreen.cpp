#include "GameScreen.h"
#include "engines/GameEngine.h"
#include "render/RenderEngine.h"
#include "ScreenManager.h"
#include "state/Sauvegarde.h"
#include "network/NetworkServer.h"
#include "network/NetworkClient.h"
#include <algorithm>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <utility>

namespace ia {
    std::optional<std::pair<board::Position, board::Orientation>> choisirRespawnDifficile(
        const players::JoueurIA& joueur,
        const board::Plateau& plateau,
        const std::vector<std::pair<board::Position, std::vector<board::Orientation>>>& options);
}

namespace screens {
    namespace {
    const sf::Color FOND_PANNEAU(10, 12, 25, 200);
    const sf::Color BLANC(240, 240, 240);
    const sf::Color GRIS(150, 150, 160);

    // Zone du journal : coin sup. gauche (1620, 20), coin inf. droit (1880, 980)
    constexpr float JOURNAL_LEFT   = 1620.f;
    constexpr float JOURNAL_TOP    = 20.f;
    constexpr float JOURNAL_RIGHT  = 1880.f;
    constexpr float JOURNAL_BOTTOM = 980.f;
    constexpr float JOURNAL_W      = JOURNAL_RIGHT - JOURNAL_LEFT;
    constexpr float JOURNAL_H      = JOURNAL_BOTTOM - JOURNAL_TOP;

    // Zone des tableaux de bord : coin sup. gauche (800, 20), coin inf. droit (1600, 980)
    constexpr float DASH_LEFT   = 800.f;
    constexpr float DASH_TOP    = 20.f;
    constexpr float DASH_RIGHT  = 1600.f;
    constexpr float DASH_BOTTOM = 980.f;
    constexpr float DASH_W      = DASH_RIGHT - DASH_LEFT;
    constexpr float DASH_GAP    = 20.f;
    constexpr float DASH_COL_W  = (DASH_W - DASH_GAP) / 2.f;
    constexpr float DASH_J1_H   = 200.f;
    constexpr float DASH_ROW_H  = 170.f;

    // Zone de la main du joueur courant : coin sup. gauche (800, 240), coin inf. droit (1600, 980)
    constexpr float HAND_LEFT   = 800.f;
    constexpr float HAND_TOP    = 240.f;
    constexpr float HAND_RIGHT  = 1600.f;
    constexpr float HAND_BOTTOM = 980.f;
    constexpr float HAND_W      = HAND_RIGHT - HAND_LEFT;
    constexpr float HAND_H      = HAND_BOTTOM - HAND_TOP;

    //Maximas de vitesse pour chaque type de cartes
    constexpr int MAX_SPEED_U_TURN  = 60 ; 
    constexpr int MAX_SPEED_ROTATE  = 420; 
    constexpr int MAX_SPEED_BACK_UP = 480; 
    constexpr int MAX_SPEED_MOVE_1  = 660; 
    constexpr int MAX_SPEED_MOVE_2  = 780; 
    constexpr int MAX_SPEED_MOVE_3  = 840;

    int trouverProchainJoueurHumain(const state::GameState& st) {
        if (st.etatTour != state::EtatTour::PROGRAMMATION) return -1;
        for (const auto& j : st.joueurs) {
            if (!j->estIA() && j->peutProgrammer() && !j->aValideProgrammation) {
                return j->getId();
            }
        }
        return -1;
    }

    bool selectionComplete(const std::vector<int>& selection, const std::vector<int>& libres) {
        if (selection.size() != 5) return libres.empty();
        for (int p : libres) {
            if (p < 0 || p >= 5 || selection[p] < 0) return false;
        }
        return true;
    }

    std::set<int>& horsTensionDemandes(const GameScreen* self) {
        static std::map<const GameScreen*, std::set<int>> parEcran;
        return parEcran[self];
    }

    struct EtatAnnonce {
        bool visible = false;
        int joueurAnnonce = -1;
        int dernierTour = -1;
    };

    EtatAnnonce& etatAnnonce(const GameScreen* self) {
        static std::map<const GameScreen*, EtatAnnonce> parEcran;
        return parEcran[self];
    }

    void reinitialiserAnnonce(const GameScreen* self) {
        etatAnnonce(self) = EtatAnnonce{};
    }

    void synchroniserAnnonce(const GameScreen* self, const state::GameState& st, int courant) {
        auto& a = etatAnnonce(self);
        if (st.etatTour != state::EtatTour::PROGRAMMATION || courant < 0) {
            a.visible = false;
            a.joueurAnnonce = -1;
            return;
        }
        if (a.joueurAnnonce != courant || a.dernierTour != st.numeroTour) {
            a.visible = true;
            a.joueurAnnonce = courant;
            a.dernierTour = st.numeroTour;
        }
    }

    sf::FloatRect rectBoutonAnnonce() {
        constexpr float w = 260.f;
        constexpr float h = 65.f;
        return {HAND_LEFT + (HAND_W - w) / 2.f, HAND_TOP + 400.f, w, h};
    }

    void drawTextCentered(sf::RenderWindow& w, const sf::Font& font, const std::string& s,
                          float cx, float cy, unsigned size, sf::Color color) {
        sf::Text t;
        t.setFont(font);
        t.setString(sf::String::fromUtf8(s.begin(), s.end()));
        t.setCharacterSize(size);
        t.setFillColor(color);
        const sf::FloatRect b = t.getLocalBounds();
        t.setOrigin(b.left + b.width / 2.f, b.top + b.height / 2.f);
        t.setPosition(cx, cy);
        w.draw(t);
    }

    sf::FloatRect rectBoutonHorsTension() {
        constexpr float size = 84.f;
        return {DASH_RIGHT - size - 18.f, DASH_TOP + 62.f, size, size};
    }

    sf::Color couleurJoueur(int id) {
        switch (id) {
            case 1: return sf::Color(235, 65, 65);    // Rouge
            case 2: return sf::Color(70, 210, 90);    // Vert
            case 3: return sf::Color(85, 150, 255);   // Bleu
            case 4: return sf::Color(50, 215, 210);   // Turquoise
            case 5: return sf::Color(235, 195, 55);   // Doré
            case 6: return sf::Color(175, 175, 185);  // Gris
            case 7: return sf::Color(225, 75, 215);   // Magenta
            case 8: return sf::Color(245, 245, 245);  // Blanc
            default: return BLANC;
        }
    }

    void drawHorsTensionIcon(sf::RenderWindow& w, render::RenderEngine& render,
                             const sf::FloatRect& r, bool actif, bool cliquable) {
        sf::Sprite sprite = render.renderSprite(
            actif ? "assets/dashboard/hors-tension/activate.jpg"
                  : "assets/dashboard/hors-tension/desactivate.jpg"
        );
        const sf::FloatRect bounds = sprite.getLocalBounds();
        if (bounds.width > 0.f && bounds.height > 0.f) {
            sprite.setScale(r.width / bounds.width, r.height / bounds.height);
        }
        sprite.setPosition(r.left, r.top);
        w.draw(sprite);

        sf::RectangleShape cadre({r.width, r.height});
        cadre.setPosition(r.left, r.top);
        cadre.setFillColor(sf::Color::Transparent);
        cadre.setOutlineThickness(cliquable ? 2.f : 1.f);
        cadre.setOutlineColor(actif ? sf::Color(255, 180, 40) : (cliquable ? BLANC : GRIS));
        w.draw(cadre);
    }

    std::vector<std::string> wrapText(const std::string& text, const sf::Font& font,
                                      unsigned size, float maxWidth) {
        std::vector<std::string> lines;
        std::istringstream iss(text);
        std::string word;
        std::string current;
        sf::Text probe;
        probe.setFont(font);
        probe.setCharacterSize(size);

        while (iss >> word) {
            std::string candidate = current.empty() ? word : (current + " " + word);
            probe.setString(sf::String::fromUtf8(candidate.begin(), candidate.end()));
            if (!current.empty() && probe.getLocalBounds().width > maxWidth) {
                lines.push_back(current);
                current = word;
            } else {
                current = std::move(candidate);
            }
        }
        if (!current.empty()) lines.push_back(current);
        return lines;
    }
 
    std::string nomCarte(players::TypeMouvement t) {
        switch (t) {
            case players::TypeMouvement::DEMI_TOUR:        return "DT";
            case players::TypeMouvement::TOURNER_A_GAUCHE: return "G";
            case players::TypeMouvement::TOURNER_A_DROITE: return "D";
            case players::TypeMouvement::RECULER_1_CASE:   return "-1";
            case players::TypeMouvement::AVANCER_1_CASE:   return "+1";
            case players::TypeMouvement::AVANCER_2_CASES:  return "+2";
            case players::TypeMouvement::AVANCER_3_CASES:  return "+3";
            default:                                       return "?";
        }
    }
 
    sf::Color couleurCarte(players::TypeMouvement t) {
        switch (t) {
            case players::TypeMouvement::DEMI_TOUR:        return sf::Color(150, 90, 170);
            case players::TypeMouvement::TOURNER_A_GAUCHE: return sf::Color(70, 130, 200);
            case players::TypeMouvement::TOURNER_A_DROITE: return sf::Color(70, 170, 190);
            case players::TypeMouvement::RECULER_1_CASE:   return sf::Color(190, 110, 70);
            case players::TypeMouvement::AVANCER_1_CASE:   return sf::Color(90, 170, 90);
            case players::TypeMouvement::AVANCER_2_CASES:  return sf::Color(130, 190, 70);
            case players::TypeMouvement::AVANCER_3_CASES:  return sf::Color(200, 190, 60);
            default:                                       return sf::Color(120, 120, 120);
        }
    }
 
    bool contient(const sf::FloatRect& r, float x, float y) { return r.contains(x, y); }

    std::string nomOrientation(board::Orientation o) {
        switch (o) {
            case board::Orientation::NORD:  return "Nord";
            case board::Orientation::EST:   return "Est";
            case board::Orientation::SUD:   return "Sud";
            case board::Orientation::OUEST: return "Ouest";
        }
        return "?";
    }

        std::string strPos(board::Position p) {
        return "(" + std::to_string(p.PosX) + "," + std::to_string(p.PosY) + ")";
    }

}

    GameScreen::GameScreen(render::AppContext& context) : Screen(context) {}

    void GameScreen::onEnter() { 
        try {
            //ctx.engine.startGame();
            selection_.assign(5, -1);
            horsTensionDemandes(this).clear();
            reinitialiserAnnonce(this);
            journal_.clear();
            stepTimer_ = 0.f;
            if (ctx.role == render::RoleReseau::CLIENT && ctx.client) {
                localId_ = ctx.client->getMyPlayerId();
            } else if (ctx.role == render::RoleReseau::HOTE) {
                localId_ = 1;
            } else if (joueurLocal() == nullptr) {
                for (const auto& j : ctx.engine.getGameState().joueurs) {
                    if (j && !j->estIA()) {
                        localId_ = j->getId();
                        break;
                    }
                }
            }
            synchroniserAnnonce(this, ctx.engine.getGameState(), localId_);
            ready = true;
        } catch (const std::exception& e) {
            std::cerr << "[Erreur] Impossible de demarrer la partie : " << e.what() << std::endl;
            ctx.goTo(ScreenId::CONFIGURATION);
        }
    }
 
    // ------------------------------------------------------------------
    // Accès au joueur local
    // ------------------------------------------------------------------
    const players::Joueur* GameScreen::joueurLocal() const {
        for (const auto& j : ctx.engine.getGameState().joueurs)
            if (j && j->getId() == localId_) return j.get();
        return nullptr;
    }

    std::string GameScreen::nomJoueur(int id) const {
        for (const auto& j : ctx.engine.getGameState().joueurs)
            if (j && j->getId() == id) return j->getName();
        return "Joueur " + std::to_string(id);
    }
 
    bool GameScreen::programmationLocaleEnCours() const {
        if (!ready) return false;
        if (ctx.engine.getGameState().etatTour != state::EtatTour::PROGRAMMATION) return false;
        const auto* j = joueurLocal();
        return j && j->peutProgrammer() && !j->aValideProgrammation;
    }
 
    // Phases (0..4) dont le registre n'est pas verrouillé : ce sont celles que l'on programme
    std::vector<int> GameScreen::phasesLibres() const {
        std::vector<int> res;
        const auto* j = joueurLocal();
        if (!j) return res;
        const auto t = j->getTableau();
        for (int p = 0; p < 5; ++p) if (!t.estVerrouille(p)) res.push_back(p);
        return res;
    }
 
    // ------------------------------------------------------------------
    // Validation de la programmation
    // ------------------------------------------------------------------
    void GameScreen::valider() {
        if (!programmationLocaleEnCours()) return;
        const auto libres = phasesLibres();
        if (!selectionComplete(selection_, libres)) return;
 
        std::array<int, 5> indices{-1, -1, -1, -1, -1};
        for (int p : libres) indices[p] = selection_[p];

        if (ctx.role == render::RoleReseau::CLIENT && ctx.client) {
            if (ctx.client->sendSubmitProg(indices)) {
                selection_.clear();
            }
            return;
        }
        if (ctx.engine.soumettreProgrammation(localId_, indices)) {
            selection_.clear();
            stepTimer_ = 0.f;
            if (ctx.role == render::RoleReseau::HOTE && ctx.server) {
                ctx.server->broadcastState(ctx.engine);
            }
        }
    }
 
    // ------------------------------------------------------------------
    // Géométrie
    // ------------------------------------------------------------------
    sf::FloatRect GameScreen::rectCarteMain(int i, int n) const {
        constexpr int COLS = 5;
        const float w = 130.f, h = 180.f, gapX = 20.f, gapY = 25.f;
        const int row = i / COLS;
        const int col = i % COLS;
        const int countInRow = std::min(COLS, std::max(0, n - row * COLS));
        const float rowW = static_cast<float>(countInRow) * w + static_cast<float>(std::max(0, countInRow - 1)) * gapX;
        const float x0 = HAND_LEFT + (HAND_W - rowW) / 2.f;
        const float y0 = HAND_TOP + 70.f;
        return {x0 + static_cast<float>(col) * (w + gapX),
                y0 + static_cast<float>(row) * (h + gapY),
                w, h};
    }
 
    sf::FloatRect GameScreen::rectRegistre(int phase) const {
        const float sw = 96.f, sh = 110.f, gap = 18.f;
        const float total = 5.f * sw + 4.f * gap;
        const float x0 = DASH_LEFT + (DASH_W - total) / 2.f;
        const float y0 = DASH_TOP + 62.f;
        return {x0 + static_cast<float>(phase) * (sw + gap), y0, sw, sh};
    }
 
    sf::FloatRect GameScreen::rectBouton() const {
        const float w = 240.f, h = 65.f;
        return {HAND_LEFT + (HAND_W - w) / 2.f, HAND_TOP + 560.f, w, h};
    }
 
    sf::FloatRect GameScreen::rectPanneauAdverse(int rang) const {
        if (rang == 0) {
            return {DASH_LEFT, DASH_TOP, DASH_W, DASH_J1_H};
        }
        const int idx = rang - 1;
        const int col = idx % 2;
        const int row = idx / 2;
        const float x = DASH_LEFT + static_cast<float>(col) * (DASH_COL_W + DASH_GAP);
        const float y = DASH_TOP + DASH_J1_H + DASH_GAP
                      + static_cast<float>(row) * (DASH_ROW_H + DASH_GAP);
        return {x, y, DASH_COL_W, DASH_ROW_H};
    }
 
    // ------------------------------------------------------------------
    // Évènements (souris / clavier)
    // ------------------------------------------------------------------
    void GameScreen::handleEvent(const sf::Event& event) {
        if (event.type == sf::Event::KeyPressed && event.key.code == sf::Keyboard::Escape)
            ctx.goTo(ScreenId::TITRE);
 
        if (!ready || !programmationLocaleEnCours()) return;

        auto& annonce = etatAnnonce(this);
        if (annonce.visible) {
            if (event.type == sf::Event::KeyPressed &&
                (event.key.code == sf::Keyboard::Return || event.key.code == sf::Keyboard::Space)) {
                annonce.visible = false;
                return;
            }
            if (event.type == sf::Event::MouseButtonPressed &&
                event.mouseButton.button == sf::Mouse::Left) {
                const float mx = static_cast<float>(event.mouseButton.x);
                const float my = static_cast<float>(event.mouseButton.y);
                if (contient(rectBoutonAnnonce(), mx, my)) {
                    annonce.visible = false;
                }
            }
            return;
        }

        if (event.type == sf::Event::KeyPressed && event.key.code == sf::Keyboard::Return) {
            valider();
            return;
        }
        if (event.type != sf::Event::MouseButtonPressed || event.mouseButton.button != sf::Mouse::Left) return;
 
        const float mx = static_cast<float>(event.mouseButton.x);
        const float my = static_cast<float>(event.mouseButton.y);
        const auto libres = phasesLibres();
        if (selection_.size() != 5) selection_.assign(5, -1);
 
        // Bouton hors-tension du joueur courant
        if (contient(rectBoutonHorsTension(), mx, my)) {
            auto& demandes = horsTensionDemandes(this);
            if (!demandes.erase(localId_)) demandes.insert(localId_);
            return;
        }

        // Bouton valider (uniquement actif lorsque tous les registres libres sont remplis)
        if (selectionComplete(selection_, libres) && contient(rectBouton(), mx, my)) {
            valider();
            return;
        }
 
        // Clic sur un registre : retire la carte placée
        for (int p : libres) {
            if (selection_[p] >= 0 && contient(rectRegistre(p), mx, my)) {
                selection_[p] = -1;
                return;
            }
        }
 
        // Clic sur une carte de la main : ajoute dans le premier registre vide (ou retire si déjà choisie)
        const auto* j = joueurLocal();
        if (!j) return;
        const int n = static_cast<int>(j->getMain().size());
        for (int i = 0; i < n; ++i) {
            if (!contient(rectCarteMain(i, n), mx, my)) continue;
            for (int p : libres) {
                if (selection_[p] == i) {
                    selection_[p] = -1;
                    return;
                }
            }
            for (int p : libres) {
                if (selection_[p] < 0) {
                    selection_[p] = i;
                    return;
                }
            }
            return;
        }
    }
 
    // ------------------------------------------------------------------
    // Logique de partie
    // ------------------------------------------------------------------
    void GameScreen::collecterEvenements() {
        for (const auto& ev : ctx.engine.getEvenements()) {
            const auto& [type, idJoueur, depart, arrivee, dir, valeur] = ev;
            const std::string nom = (idJoueur == -1) ? "Plateau" : nomJoueur(idJoueur);
            std::string msg;

            switch (type) {
                case state::TypeEvenement::CARTE_REVELEE:
                    msg = nom + " revele la carte : ";
                    if (valeur <= MAX_SPEED_U_TURN) {
                        msg += "Demi-tour ";
                    } else if (valeur <= MAX_SPEED_ROTATE) {
                        if ((valeur / 10) % 2 == 0) { // Si dizaine de la vitesse paire => Rotation vers la droite sinon rotation vers la gauche
                            msg += "Tourne a droite ";
                        } else {
                            msg += "Tourne a gauche ";
                        }
                    } else if (valeur <= MAX_SPEED_BACK_UP) {
                        msg += "Recule de 1 case ";
                    } else if (valeur <= MAX_SPEED_MOVE_1) {
                        msg += "Avance de 1 case ";
                    } else if (valeur <= MAX_SPEED_MOVE_2) {
                        msg += "Avance de 2 cases ";
                    } else if (valeur <= MAX_SPEED_MOVE_3) {
                        msg += "Avance de 3 cases ";
                    } else {
                        msg += " ? ";
                    }
                    msg += "(vitesse : " + std::to_string(valeur) + ")"; 
                    break;
                case state::TypeEvenement::ROBOT_DEPLACE:
                    msg = nom + " se deplace " + strPos(depart) + " -> " + strPos(arrivee);
                    break;
                case state::TypeEvenement::ROBOT_PIVOTE:
                    msg = nom + " pivote (" + nomOrientation(dir) + ")";
                    break;
                case state::TypeEvenement::ROBOT_POUSSE:
                    msg = nom + " est pousse -> " + strPos(arrivee);
                    break;
                case state::TypeEvenement::LASER_TIRE:
                    msg = nom + " tire un laser " + strPos(depart) + " -> " + strPos(arrivee);
                    break;
                case state::TypeEvenement::DEGAT_RECU:
                    msg = nom + " recoit " + std::to_string(valeur) + " degat(s)";
                    break;
                case state::TypeEvenement::REGISTRE_VERROUILLE:
                    msg = nom + " : registre " + std::to_string(valeur) + " verrouille !";
                    break;
                case state::TypeEvenement::ROBOT_DETRUIT:
                    msg = nom + " est detruit ! (vies : " + std::to_string(valeur) + ")";
                    break;
                case state::TypeEvenement::ROBOT_REAPPARU:
                    msg = nom + " reapparait en " + strPos(arrivee) + " (" + nomOrientation(dir) + ")";
                    break;
                case state::TypeEvenement::DRAPEAU_TOUCHE:
                    msg = nom + " touche le drapeau " + std::to_string(valeur);
                    break;
                case state::TypeEvenement::ARCHIVE_MAJ:
                    msg = nom + " met a jour son archive " + strPos(arrivee);
                    break;
                case state::TypeEvenement::ROBOT_REPARE:
                    msg = nom + " repare " + std::to_string(valeur) + " degat(s)";
                    break;
                case state::TypeEvenement::EQUIPEMENT_PIOCHE:
                    msg = nom + " pioche l'equipement #" + std::to_string(valeur);
                    break;
                case state::TypeEvenement::EQUIPEMENT_DEFAUSSE:
                    msg = nom + " defausse l'equipement #" + std::to_string(valeur);
                    break;
                case state::TypeEvenement::HORS_TENSION_ACTIVE:
                    msg = nom + " est hors tension";
                    break;
                case state::TypeEvenement::VICTOIRE:
                    msg = nom + " remporte la partie !";
                    break;
                case state::TypeEvenement::PARTIE_SAUVEGARDEE:
                    msg = "Sauvegarde automatique effectuee";
                    break;
            }

            if (!msg.empty()) {
                // Evite d'empiler plusieurs "Sauvegarde automatique effectuee" a la suite
                if (type == state::TypeEvenement::PARTIE_SAUVEGARDEE &&
                    !journal_.empty() && journal_.back() == msg) {
                    continue;
                }
                journal_.push_back(msg);
                while (journal_.size() > MAX_JOURNAL) journal_.pop_front();
            }
        }
        ctx.engine.viderEvenements();
    }
 
    // Décisions automatiques : IA/bots, hors tension, respawn
    void GameScreen::gererActionsAutomatiques() {
        const auto& st = ctx.engine.getGameState();
        const auto etat = st.etatTour;

        std::vector<std::shared_ptr<players::Joueur>> joueursCopy = st.joueurs;

        if (etat == state::EtatTour::PROGRAMMATION) {
            for (const auto& j : joueursCopy) {
                if (!j || !j->peutProgrammer() || j->aValideProgrammation) continue;
                if (j->estIA()) {
                    ctx.engine.soumettreProgrammation(j->getId(), j->choisirProgrammation(st.plateau));
                }
            }
        } else if (etat == state::EtatTour::DECLARATION_HORS_TENSION) {
            auto& demandes = horsTensionDemandes(this);
            for (const auto& j : joueursCopy) {
                if (!j || !j->peutProgrammer() || j->aDeclareHorsTension) continue;
                const bool actif = j->estIA() ? j->choisirHorsTension() : (demandes.erase(j->getId()) > 0);
                ctx.engine.declarerHorsTension(j->getId(), actif);
            }
            demandes.clear();
        } else if (etat == state::EtatTour::MAINTIEN_HORS_TENSION) {
            for (const auto& j : joueursCopy) {
                if (!j || j->estElimine() || j->aReponduMaintienHorsTension) continue;
                ctx.engine.repondreMaintienHorsTension(j->getId(), j->estIA() ? j->choisirMaintienHorsTension() : false);
            }
        } else if (etat == state::EtatTour::PREPARATION_FIN_TOUR) {
            for (int id : st.ordreDestructionTour) {
                const players::Joueur* j = st.trouverJoueur(id);
                if (!j || !j->enAttenteRespawn) continue;
                auto pos = ctx.engine.getPositionsRespawnValides(id);
                if (pos.empty()) continue;

                if (const auto* jIA = dynamic_cast<const players::JoueurIA*>(j);
                    jIA && jIA->getNiveau() == players::NiveauIA::Difficile) {
                    std::vector<std::pair<board::Position, std::vector<board::Orientation>>> options;
                    options.reserve(pos.size());
                    for (const auto& p : pos) {
                        auto dirs = ctx.engine.getDirectionsRespawnValides(id, p);
                        if (!dirs.empty()) options.emplace_back(p, std::move(dirs));
                    }
                    if (auto choix = ia::choisirRespawnDifficile(*jIA, st.plateau, options)) {
                        ctx.engine.choisirRespawn(id, choix->first, choix->second, false);
                        continue;
                    }
                }

                auto dirs = ctx.engine.getDirectionsRespawnValides(id, pos.front());
                if (dirs.empty()) continue;
                ctx.engine.choisirRespawn(id, pos.front(), dirs.front(), false);
            }
        }
    }
 
    void GameScreen::update(float dt) {
        if (!ready) return;

        // --- Mode CLIENT : on recoit l'etat et les evenements depuis l'hote ---
        if (ctx.role == render::RoleReseau::CLIENT && ctx.client) {
            for (const auto& msg : ctx.client->pollMessages()) {
                if (msg.get("type", "").asString() == "STATE") {
                    state::GameState vue = ctx.engine.getGameState();
                    bool dummy = false;
                    if (state::Sauvegarde::etatFromJson(msg["etat"], vue, dummy)) {
                        ctx.engine.setGameState(std::move(vue));
                    }
                    for (const auto& o : msg["evenements"]) {
                        const std::string nom = (o.get("joueur", -1).asInt() == -1)
                                                    ? "Plateau"
                                                    : nomJoueur(o.get("joueur", 0).asInt());
                        journal_.push_back(nom + " : evenement #" + std::to_string(o.get("type", 0).asInt()));
                        while (journal_.size() > MAX_JOURNAL) journal_.pop_front();
                    }
                }
            }
            if (!programmationLocaleEnCours()) selection_.clear();
            return;
        }

        // --- Mode HOTE : traiter les actions recues des clients ---
        bool dirty = false;
        if (ctx.role == render::RoleReseau::HOTE && ctx.server) {
            dirty |= ctx.server->updateGame(ctx.engine);
        }

        const auto& st = ctx.engine.getGameState();
        if (st.etatTour != state::EtatTour::PARTIE_TERMINEE) {
            gererActionsAutomatiques();

            if (!programmationLocaleEnCours()) selection_.clear();

            if (!programmationLocaleEnCours()) {
                stepTimer_ += dt;
                const bool execution = st.etatTour == state::EtatTour::EXECUTION_PHASES;
                const float delai = execution ? DELAI_ETAPE : 0.15f;
                if (stepTimer_ >= delai) {
                    stepTimer_ = 0.f;
                    ctx.engine.executerEtapeSuivante();
                    dirty = true;
                }
            }
        }

        // Diffuser AUX CLIENTS avant de vider les evenements !
        if (ctx.role == render::RoleReseau::HOTE && ctx.server &&
            (dirty || !ctx.engine.getEvenements().empty())) {
            ctx.server->broadcastState(ctx.engine);
        }

        collecterEvenements();
    }
 
    // ------------------------------------------------------------------
    // Rendu
    // ------------------------------------------------------------------
    void GameScreen::drawText(sf::RenderWindow& w, const std::string& s, float x, float y,
                              unsigned size, sf::Color color) const {
        sf::Text t;
        t.setFont(ctx.font);
        t.setString(sf::String::fromUtf8(s.begin(), s.end()));
        t.setCharacterSize(size);
        t.setFillColor(color);
        t.setPosition(x, y);
        w.draw(t);
    }
 
    void GameScreen::drawCarte(sf::RenderWindow& w, const players::CarteProgramme& c,
                               sf::FloatRect r, bool selectionnee, bool verrouillee) const {
        sf::RectangleShape rect({r.width, r.height});
        rect.setPosition(r.left, r.top);
        sf::Color base = couleurCarte(c.type);
        if (verrouillee) base = sf::Color(base.r / 3, base.g / 3, base.b / 3);
        else if (selectionnee) base = sf::Color(base.r / 2, base.g / 2, base.b / 2);
        rect.setFillColor(base);
        rect.setOutlineThickness(selectionnee ? 3.f : 2.f);
        rect.setOutlineColor(selectionnee ? sf::Color(255, 220, 0) : sf::Color(20, 20, 20));
        w.draw(rect);
 
        const unsigned taille = static_cast<unsigned>(std::max(11.f, r.width * 0.15f));
        drawText(w, nomCarte(c.type), r.left + 6.f, r.top + 8.f, taille, BLANC);
        drawText(w, "Vit. " + std::to_string(c.vitesse), r.left + 6.f, r.top + r.height - taille - 12.f, taille, BLANC);
        if (verrouillee) drawText(w, "VERROUILLE", r.left + 6.f, r.top + r.height / 2.f, taille - 1, sf::Color(255, 120, 120));
    }
 
    void GameScreen::drawJournal(sf::RenderWindow& w) const {
        sf::RectangleShape fond({JOURNAL_W, JOURNAL_H});
        fond.setPosition(JOURNAL_LEFT, JOURNAL_TOP);
        fond.setFillColor(FOND_PANNEAU);
        fond.setOutlineThickness(1.f);
        fond.setOutlineColor(GRIS);
        w.draw(fond);

        const float padX = 10.f;
        const auto& st = ctx.engine.getGameState();
        drawText(w, "Tour " + std::to_string(st.numeroTour) + " - Phase " + std::to_string(st.phaseCourante) + "/5",
                 JOURNAL_LEFT + padX, JOURNAL_TOP + 10.f, 16, sf::Color(255, 220, 0));

        const float startY = JOURNAL_TOP + 40.f;
        const float lineH  = 20.f;
        const float maxW   = JOURNAL_W - 2.f * padX;
        std::vector<std::string> wrapped;
        for (const auto& l : journal_) {
            auto lines = wrapText(l, ctx.font, 14, maxW);
            wrapped.insert(wrapped.end(), lines.begin(), lines.end());
        }

        const std::size_t maxLines = static_cast<std::size_t>(std::max(0.f, (JOURNAL_BOTTOM - 10.f - startY) / lineH));
        const std::size_t first = wrapped.size() > maxLines ? wrapped.size() - maxLines : 0;
        float y = startY;
        for (std::size_t i = first; i < wrapped.size(); ++i) {
            drawText(w, wrapped[i], JOURNAL_LEFT + padX, y, 14, BLANC);
            y += lineH;
        }
    }
 
    void GameScreen::drawTableauxAdverses(sf::RenderWindow& w) const {
        const auto& joueurs = ctx.engine.getGameState().joueurs;
        if (joueurs.empty()) return;

        const bool enProg = programmationLocaleEnCours();
        const int topId = enProg ? localId_ : joueurs.front()->getId();
        const auto& demandesHT = horsTensionDemandes(this);
        int rangAdverse = 1;

        for (const auto& j : joueurs) {
            if (!j) continue;
            const bool estTop = (j->getId() == topId);
            const sf::FloatRect p = rectPanneauAdverse(estTop ? 0 : rangAdverse++);
            const auto t = j->getTableau();
 
            sf::RectangleShape fond({p.width, p.height});
            fond.setPosition(p.left, p.top);
            fond.setFillColor(FOND_PANNEAU);
            fond.setOutlineThickness(1.f);
            fond.setOutlineColor(GRIS);
            w.draw(fond);
 
            const float padX = estTop ? 16.f : 12.f;
            const unsigned titleSize = estTop ? 18 : 16;
            const unsigned infoSize  = estTop ? 15 : 14;
            const int idRobot = j->getRobot().getIdJoueur() > 0 ? j->getRobot().getIdJoueur() : j->getId();

            sf::Text nomText;
            nomText.setFont(ctx.font);
            nomText.setString(j->getName());
            nomText.setCharacterSize(titleSize);
            nomText.setFillColor(couleurJoueur(idRobot));
            nomText.setPosition(p.left + padX, p.top + 8.f);
            w.draw(nomText);

            if (j->estElimine()) {
                drawText(w, "  [ELIMINE]", p.left + padX + nomText.getLocalBounds().width,
                         p.top + 8.f, titleSize, sf::Color(255, 120, 120));
            } else if (t.horsTensionActif) {
                drawText(w, "  [HORS TENSION]", p.left + padX + nomText.getLocalBounds().width,
                         p.top + 8.f, titleSize, sf::Color(255, 180, 40));
            }

            drawText(w, "Vies : " + std::to_string(t.getVies()) + "   Degats : " + std::to_string(t.getDegats()),
                     p.left + padX, p.top + (estTop ? 34.f : 32.f), infoSize, GRIS);

            const bool htActif = t.horsTensionActif || t.horsTensionAnnonce || demandesHT.count(j->getId()) > 0;
            if (estTop) {
                const sf::FloatRect htRect = rectBoutonHorsTension();
                drawHorsTensionIcon(w, ctx.render, htRect, htActif, enProg);
            } else {
                const sf::FloatRect htRect{p.left + p.width - 44.f - 12.f, p.top + 8.f, 44.f, 44.f};
                drawHorsTensionIcon(w, ctx.render, htRect, htActif, false);
            }

            if (estTop && enProg) {
                const auto main = j->getMain();
                for (int i = 0; i < 5; ++i) {
                    const sf::FloatRect r = rectRegistre(i);
                    sf::RectangleShape slot({r.width, r.height});
                    slot.setPosition(r.left, r.top);
                    slot.setFillColor(sf::Color(25, 25, 35, 200));
                    slot.setOutlineThickness(2.f);
                    slot.setOutlineColor(GRIS);
                    w.draw(slot);
                    drawText(w, "Phase " + std::to_string(i + 1), r.left + 4.f, r.top + r.height + 2.f, 12, GRIS);

                    if (t.estVerrouille(i)) {
                        if (const auto& c = t.getRegistre(i)) drawCarte(w, *c, r, false, true);
                    } else if (selection_.size() == 5 && selection_[i] >= 0 &&
                               selection_[i] < static_cast<int>(main.size())) {
                        drawCarte(w, main[selection_[i]], r, true, false);
                    }
                }
                continue;
            }
 
            const float sw  = estTop ? 96.f : 64.f;
            const float sh  = estTop ? 110.f : 86.f;
            const float gap = estTop ? 18.f : 10.f;

            for (int i = 0; i < 5; ++i) {
                sf::FloatRect s = estTop
                    ? rectRegistre(i)
                    : sf::FloatRect{p.left + (p.width - (5.f * sw + 4.f * gap)) / 2.f
                                      + static_cast<float>(i) * (sw + gap),
                                    p.top + 64.f, sw, sh};
                sf::RectangleShape slot({sw, sh});
                slot.setPosition(s.left, s.top);
                slot.setOutlineThickness(1.f);
                slot.setOutlineColor(GRIS);
 
                if (const auto& c = t.getRegistre(i)) {
                    if (t.estRevele(i)) {
                        slot.setFillColor(couleurCarte(c->type));
                        w.draw(slot);
                        drawText(w, std::to_string(c->vitesse), s.left + 5.f, s.top + 5.f, estTop ? 14 : 12, BLANC);
                        drawText(w, nomCarte(c->type).substr(0, 5), s.left + 5.f, s.top + sh * 0.45f, estTop ? 18 : 14, BLANC);
                    } else {
                        slot.setFillColor(sf::Color(60, 60, 90));   // carte face cachée
                        w.draw(slot);
                        drawText(w, "?", s.left + sw / 2.f - (estTop ? 7.f : 5.f),
                                 s.top + sh / 2.f - (estTop ? 17.f : 14.f), estTop ? 28 : 22, GRIS);
                    }
                    if (t.estVerrouille(i)) {
                        drawText(w, "X", s.left + sw - (estTop ? 16.f : 14.f),
                                 s.top + sh - (estTop ? 20.f : 18.f), estTop ? 14 : 12, sf::Color(255, 120, 120));
                    }
                } else {
                    slot.setFillColor(sf::Color(25, 25, 35));
                    w.draw(slot);
                }
            }
        }
    }
 
    void GameScreen::drawProgrammationLocale(sf::RenderWindow& w) const {
        if (!programmationLocaleEnCours()) return;
        const auto* j = joueurLocal();
        if (!j) return;

        // Rectangle noir semi-transparent (800, 240) -> (1600, 980)
        sf::RectangleShape fond({HAND_W, HAND_H});
        fond.setPosition(HAND_LEFT, HAND_TOP);
        fond.setFillColor(sf::Color(0, 0, 0, 200));
        fond.setOutlineThickness(1.f);
        fond.setOutlineColor(GRIS);
        w.draw(fond);

        const int idRobot = j->getRobot().getIdJoueur() > 0 ? j->getRobot().getIdJoueur() : j->getId();
        const sf::Color accent = couleurJoueur(idRobot);

        if (etatAnnonce(this).visible) {
            const float cx = HAND_LEFT + HAND_W / 2.f;
            const std::string avant = "C'est au tour de ";
            const std::string nom = j->getName();
            const std::string apres = " de programmer";
            const unsigned tailleMsg = 26;

            sf::Text tAvant(sf::String::fromUtf8(avant.begin(), avant.end()), ctx.font, tailleMsg);
            sf::Text tNom(sf::String::fromUtf8(nom.begin(), nom.end()), ctx.font, tailleMsg);
            sf::Text tApres(sf::String::fromUtf8(apres.begin(), apres.end()), ctx.font, tailleMsg);
            tAvant.setFillColor(BLANC);
            tNom.setFillColor(accent);
            tApres.setFillColor(BLANC);

            const float wAvant = tAvant.findCharacterPos(tAvant.getString().getSize()).x;
            const float wNom = tNom.findCharacterPos(tNom.getString().getSize()).x;
            const float wApres = tApres.findCharacterPos(tApres.getString().getSize()).x;
            const float totalW = wAvant + wNom + wApres;
            const float msgY = HAND_TOP + 280.f;

            if (totalW <= HAND_W - 60.f) {
                const float x0 = cx - totalW / 2.f;
                tAvant.setPosition(x0, msgY);
                tNom.setPosition(x0 + wAvant, msgY);
                tApres.setPosition(x0 + wAvant + wNom, msgY);
                w.draw(tAvant);
                w.draw(tNom);
                w.draw(tApres);
            } else {
                drawTextCentered(w, ctx.font, "C'est au tour de", cx, msgY - 40.f, tailleMsg, BLANC);
                drawTextCentered(w, ctx.font, nom, cx, msgY, tailleMsg + 4, accent);
                drawTextCentered(w, ctx.font, "de programmer", cx, msgY + 42.f, tailleMsg, BLANC);
            }

            const sf::FloatRect b = rectBoutonAnnonce();
            const sf::Vector2i mouse = sf::Mouse::getPosition(w);
            const bool survol = contient(b, static_cast<float>(mouse.x), static_cast<float>(mouse.y));

            sf::RectangleShape btn({b.width, b.height});
            btn.setPosition(b.left, b.top);
            btn.setFillColor(survol ? sf::Color(55, 190, 88) : sf::Color(40, 160, 70));
            btn.setOutlineThickness(2.f);
            btn.setOutlineColor(BLANC);
            w.draw(btn);

            drawTextCentered(w, ctx.font, "Programmer",
                             b.left + b.width / 2.f, b.top + b.height / 2.f, 24, BLANC);
            return;
        }

        const auto libres = phasesLibres();
        int nbPlaces = 0;
        if (selection_.size() == 5) {
            for (int p : libres) {
                if (selection_[p] >= 0) ++nbPlaces;
            }
        }
        sf::Text nomText;
        nomText.setFont(ctx.font);
        nomText.setString(j->getName());
        nomText.setCharacterSize(18);
        nomText.setFillColor(accent);
        nomText.setPosition(HAND_LEFT + 20.f, HAND_TOP + 18.f);
        w.draw(nomText);

        drawText(w, " : choisissez vos cartes (" + std::to_string(nbPlaces) + "/"
                    + std::to_string(libres.size()) + ")",
                 HAND_LEFT + 20.f + nomText.getLocalBounds().width + 4.f, HAND_TOP + 18.f,
                 18, sf::Color(255, 220, 0));

        // Main (9 cartes ou moins si dégâts)
        const auto main = j->getMain();
        const int n = static_cast<int>(main.size());
        for (int i = 0; i < n; ++i) {
            const bool choisie = std::find(selection_.begin(), selection_.end(), i) != selection_.end();
            drawCarte(w, main[i], rectCarteMain(i, n), choisie, false);
        }

        // Bouton valider : apparaît uniquement lorsque tous les registres libres sont remplis
        if (selectionComplete(selection_, libres)) {
            const sf::FloatRect b = rectBouton();
            sf::RectangleShape btn({b.width, b.height});
            btn.setPosition(b.left, b.top);
            btn.setFillColor(sf::Color(40, 160, 70));
            btn.setOutlineThickness(2.f);
            btn.setOutlineColor(BLANC);
            w.draw(btn);

            sf::Text label;
            label.setFont(ctx.font);
            label.setString("Valider");
            label.setCharacterSize(24);
            label.setFillColor(BLANC);
            const sf::FloatRect bounds = label.getLocalBounds();
            label.setPosition(b.left + (b.width - bounds.width) / 2.f - bounds.left,
                              b.top + (b.height - bounds.height) / 2.f - bounds.top);
            w.draw(label);
        }
    }
 
    void GameScreen::draw(sf::RenderWindow& window) {
        if (!ready) return;
        winSize_ = sf::Vector2f(window.getSize());
 
        ctx.render.update(ctx.engine);   // plateau, robots...
 
        drawJournal(window);
        drawTableauxAdverses(window);
        drawProgrammationLocale(window);
 
        if (ctx.engine.getGameState().etatTour == state::EtatTour::PARTIE_TERMINEE) {
            const int g = ctx.engine.getGameState().idGagnant;
            drawText(window, g == -1 ? "Partie terminee" : "Vainqueur : " + nomJoueur(g),
                     winSize_.x / 2.f - 120.f, winSize_.y / 2.f - 20.f, 32, sf::Color(255, 220, 0));
        }
    }
    
    std::string GameScreen::backgroundPath() const {
    return "assets/background/Game.png";
    }
}