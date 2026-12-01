#include "GameScreen.h"
#include "engines/GameEngine.h"
#include "engines/RenderEngine.h"
#include "ScreenManager.h"
#include <iostream>

namespace screens {
    namespace {
    const sf::Color FOND_PANNEAU(10, 12, 25, 200);
    const sf::Color BLANC(240, 240, 240);
    const sf::Color GRIS(150, 150, 160);
 
    std::string nomCarte(players::TypeMouvement t) {
        switch (t) {
            case players::TypeMouvement::DEMI_TOUR:        return "Demi-tour";
            case players::TypeMouvement::TOURNER_A_GAUCHE: return "Gauche";
            case players::TypeMouvement::TOURNER_A_DROITE: return "Droite";
            case players::TypeMouvement::RECULER_1_CASE:   return "Reculer 1";
            case players::TypeMouvement::AVANCER_1_CASE:   return "Avancer 1";
            case players::TypeMouvement::AVANCER_2_CASES:  return "Avancer 2";
            case players::TypeMouvement::AVANCER_3_CASES:  return "Avancer 3";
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
    }

    GameScreen::GameScreen(engines::AppContext& context) : Screen(context) {}

    void GameScreen::onEnter() { 
        try {
            //ctx.engine.startGame();
            selection_.clear();
            journal_.clear();
            stepTimer_ = 0.f;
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
            if (j.getId() == localId_) return &j;
        return nullptr;
    }
 
    std::string GameScreen::nomJoueur(int id) const {
        for (const auto& j : ctx.engine.getGameState().joueurs)
            if (j.getId() == id) return j.getName();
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
        if (selection_.size() != libres.size()) return;
 
        std::array<int, 5> indices{-1, -1, -1, -1, -1};
        for (std::size_t k = 0; k < libres.size(); ++k) indices[libres[k]] = selection_[k];
 
        if (ctx.engine.soumettreProgrammation(localId_, indices)) {
            selection_.clear();
            stepTimer_ = 0.f;
        }
    }
 
    // ------------------------------------------------------------------
    // Géométrie
    // ------------------------------------------------------------------
    sf::FloatRect GameScreen::rectCarteMain(int i, int n) const {
        const float marge = 20.f, gap = 10.f;
        float w = std::min(110.f, (winSize_.x - 2 * marge - (n - 1) * gap) / std::max(n, 1));
        float h = w * 1.35f;
        float total = n * w + (n - 1) * gap;
        float x0 = (winSize_.x - total) / 2.f;
        return {x0 + i * (w + gap), winSize_.y - h - 15.f, w, h};
    }
 
    sf::FloatRect GameScreen::rectRegistre(int phase) const {
        const float w = 90.f, h = 120.f, gap = 12.f;
        float total = 5 * w + 4 * gap;
        float x0 = (winSize_.x - total) / 2.f;
        float yMain = rectCarteMain(0, 9).top;
        return {x0 + phase * (w + gap), yMain - h - 45.f, w, h};
    }
 
    sf::FloatRect GameScreen::rectBouton() const {
        sf::FloatRect dernier = rectRegistre(4);
        return {dernier.left + dernier.width + 30.f, dernier.top + dernier.height / 2.f - 25.f, 160.f, 50.f};
    }
 
    sf::FloatRect GameScreen::rectPanneauAdverse(int rang) const {
        return {winSize_.x - 270.f, 10.f + rang * 120.f, 260.f, 110.f};
    }
 
    // ------------------------------------------------------------------
    // Évènements (souris / clavier)
    // ------------------------------------------------------------------
    void GameScreen::handleEvent(const sf::Event& event) {
        if (event.type == sf::Event::KeyPressed && event.key.code == sf::Keyboard::Escape)
            ctx.goTo(ScreenId::TITRE);
 
        if (!ready || !programmationLocaleEnCours()) return;
 
        if (event.type == sf::Event::KeyPressed && event.key.code == sf::Keyboard::Return) {
            valider();
            return;
        }
        if (event.type != sf::Event::MouseButtonPressed || event.mouseButton.button != sf::Mouse::Left) return;
 
        const float mx = static_cast<float>(event.mouseButton.x);
        const float my = static_cast<float>(event.mouseButton.y);
        const auto libres = phasesLibres();
 
        // Bouton valider
        if (contient(rectBouton(), mx, my)) { valider(); return; }
 
        // Clic sur un registre : retire la carte placée
        for (std::size_t k = 0; k < libres.size(); ++k) {
            if (k < selection_.size() && contient(rectRegistre(libres[k]), mx, my)) {
                selection_.erase(selection_.begin() + k);
                return;
            }
        }
 
        // Clic sur une carte de la main : ajoute (ou retire si déjà choisie)
        const auto* j = joueurLocal();
        if (!j) return;
        const int n = static_cast<int>(j->getMain().size());
        for (int i = 0; i < n; ++i) {
            if (!contient(rectCarteMain(i, n), mx, my)) continue;
            auto it = std::find(selection_.begin(), selection_.end(), i);
            if (it != selection_.end()) selection_.erase(it);
            else if (selection_.size() < libres.size()) selection_.push_back(i);
            return;
        }
    }
 
    // ------------------------------------------------------------------
    // Logique de partie
    // ------------------------------------------------------------------
    void GameScreen::collecterEvenements() {
        for (const auto& ev : ctx.engine.getEvenements()) {
            [[maybe_unused]] const auto& [type, idJoueur, depart, arrivee, dir, valeur] = ev;
            const std::string nom = nomJoueur(idJoueur);
            std::string msg;
            switch (type) {
                case engines::TypeEvenement::CARTE_REVELEE:
                    msg = nom + " révèle une carte (vitesse " + std::to_string(valeur) + ")"; break;
                case engines::TypeEvenement::DRAPEAU_TOUCHE:
                    msg = nom + " touche le drapeau " + std::to_string(valeur); break;
                case engines::TypeEvenement::VICTOIRE:
                    msg = nom + " remporte la partie !"; break;
                case engines::TypeEvenement::ARCHIVE_MAJ:
                    msg = nom + " met à jour sa sauvegarde"; break;
                case engines::TypeEvenement::ROBOT_REPARE:
                    msg = nom + " répare son robot"; break;
                case engines::TypeEvenement::ROBOT_REAPPARU:
                    msg = nom + " réapparaît"; break;
                case engines::TypeEvenement::HORS_TENSION_ACTIVE:
                    msg = nom + " est hors tension"; break;
                default:
                    msg = nom + " : évènement #" + std::to_string(static_cast<int>(type)); break;
            }
            journal_.push_back(msg);
            while (journal_.size() > MAX_JOURNAL) journal_.pop_front();
        }
        ctx.engine.viderEvenements();
    }
 
    // Décisions automatiques : IA/bots, hors tension, respawn
    void GameScreen::gererActionsAutomatiques() {
        const auto etat = ctx.engine.getGameState().etatTour;
 
        // On copie les ids car les appels au moteur modifient l'état
        std::vector<int> ids;
        for (const auto& j : ctx.engine.getGameState().joueurs) ids.push_back(j.getId());
 
        if (etat == state::EtatTour::PROGRAMMATION) {
            for (int id : ids) if (id != localId_) ctx.engine.completerProgrammationAleatoire(id);
        } else if (etat == state::EtatTour::DECLARATION_HORS_TENSION) {
            for (int id : ids) ctx.engine.declarerHorsTension(id, false);
        } else if (etat == state::EtatTour::MAINTIEN_HORS_TENSION) {
            for (int id : ids) ctx.engine.repondreMaintienHorsTension(id, false);
        } else if (etat == state::EtatTour::PREPARATION_FIN_TOUR) {
            // Respawn automatique (premier emplacement/direction valide), dans l'ordre de destruction
            for (int id : ctx.engine.getGameState().ordreDestructionTour) {
                const players::Joueur* j = nullptr;
                for (const auto& cand : ctx.engine.getGameState().joueurs)
                    if (cand.getId() == id) { j = &cand; break; }
                if (!j || !j->enAttenteRespawn) continue;
                auto pos = ctx.engine.getPositionsRespawnValides(id);
                if (pos.empty()) continue;
                auto dirs = ctx.engine.getDirectionsRespawnValides(id, pos.front());
                if (dirs.empty()) continue;
                ctx.engine.choisirRespawn(id, pos.front(), dirs.front(), false);
            }
        }
    }
 
    void GameScreen::update(float dt) {
        if (!ready) return;
 
        collecterEvenements();
 
        const auto& st = ctx.engine.getGameState();
        if (st.etatTour == state::EtatTour::PARTIE_TERMINEE) return;
 
        gererActionsAutomatiques();
 
        // Si ce n'est plus à nous de programmer, on vide la sélection
        if (!programmationLocaleEnCours()) selection_.clear();
 
        // En attente du joueur local : on ne fait pas avancer le moteur
        if (programmationLocaleEnCours()) return;
 
        stepTimer_ += dt;
        const bool execution = st.etatTour == state::EtatTour::EXECUTION_PHASES;
        const float delai = execution ? DELAI_ETAPE : 0.15f;
        if (stepTimer_ >= delai) {
            stepTimer_ = 0.f;
            // NB : si des dégâts laser attendent une validation (degatsEnAttenteValidation),
            // le moteur reste bloqué tant que cette validation n'est pas faite (à brancher ici).
            ctx.engine.executerEtapeSuivante();
        }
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
        const float h = 36.f + MAX_JOURNAL * 22.f;
        sf::RectangleShape fond({400.f, h});
        fond.setPosition(10.f, 10.f);
        fond.setFillColor(FOND_PANNEAU);
        w.draw(fond);
 
        const auto& st = ctx.engine.getGameState();
        drawText(w, "Tour " + std::to_string(st.numeroTour) + " - Phase " + std::to_string(st.phaseCourante) + "/5",
                 20.f, 14.f, 16, sf::Color(255, 220, 0));
        float y = 40.f;
        for (const auto& l : journal_) {
            drawText(w, l, 20.f, y, 14, BLANC);
            y += 22.f;
        }
    }
 
    void GameScreen::drawTableauxAdverses(sf::RenderWindow& w) const {
        int rang = 0;
        for (const auto& j : ctx.engine.getGameState().joueurs) {
            if (j.getId() == localId_) continue;
            const sf::FloatRect p = rectPanneauAdverse(rang++);
            const auto t = j.getTableau();
 
            sf::RectangleShape fond({p.width, p.height});
            fond.setPosition(p.left, p.top);
            fond.setFillColor(FOND_PANNEAU);
            fond.setOutlineThickness(1.f);
            fond.setOutlineColor(GRIS);
            w.draw(fond);
 
            std::string titre = j.getName();
            if (j.estElimine()) titre += "  [ELIMINE]";
            else if (t.horsTensionActif) titre += "  [HORS TENSION]";
            drawText(w, titre, p.left + 8.f, p.top + 6.f, 15, BLANC);
            drawText(w, "Vies : " + std::to_string(t.getVies()) + "   Degats : " + std::to_string(t.getDegats()),
                     p.left + 8.f, p.top + 28.f, 13, GRIS);
 
            const float sw = 44.f, sh = 50.f, gap = 6.f;
            for (int i = 0; i < 5; ++i) {
                sf::FloatRect s{p.left + 8.f + i * (sw + gap), p.top + 52.f, sw, sh};
                sf::RectangleShape slot({sw, sh});
                slot.setPosition(s.left, s.top);
                slot.setOutlineThickness(1.f);
                slot.setOutlineColor(GRIS);
 
                if (const auto& c = t.getRegistre(i)) {
                    if (t.estRevele(i)) {
                        slot.setFillColor(couleurCarte(c->type));
                        w.draw(slot);
                        drawText(w, std::to_string(c->vitesse), s.left + 4.f, s.top + 4.f, 12, BLANC);
                        drawText(w, nomCarte(c->type).substr(0, 5), s.left + 4.f, s.top + 28.f, 10, BLANC);
                    } else {
                        slot.setFillColor(sf::Color(60, 60, 90));   // carte face cachée
                        w.draw(slot);
                        drawText(w, "?", s.left + sw / 2.f - 4.f, s.top + 12.f, 18, GRIS);
                    }
                    if (t.estVerrouille(i)) drawText(w, "X", s.left + sw - 12.f, s.top + sh - 16.f, 12, sf::Color(255, 120, 120));
                } else {
                    slot.setFillColor(sf::Color(25, 25, 35));
                    w.draw(slot);
                }
            }
        }
    }
 
    void GameScreen::drawProgrammationLocale(sf::RenderWindow& w) const {
        const auto* j = joueurLocal();
        if (!j) return;
        const auto t = j->getTableau();
        const bool actif = programmationLocaleEnCours();
 
        // Infos du joueur local
        drawText(w, j->getName() + "  -  Vies : " + std::to_string(t.getVies()) +
                    "   Degats : " + std::to_string(t.getDegats()),
                 rectRegistre(0).left, rectRegistre(0).top - 32.f, 16, BLANC);
 
        // 5 registres
        const auto libres = phasesLibres();
        for (int p = 0; p < 5; ++p) {
            const sf::FloatRect r = rectRegistre(p);
            const auto it = std::find(libres.begin(), libres.end(), p);
            const int k = (it == libres.end()) ? -1 : static_cast<int>(it - libres.begin());
 
            sf::RectangleShape slot({r.width, r.height});
            slot.setPosition(r.left, r.top);
            slot.setFillColor(sf::Color(25, 25, 35, 200));
            slot.setOutlineThickness(2.f);
            slot.setOutlineColor(GRIS);
            w.draw(slot);
            drawText(w, "Phase " + std::to_string(p + 1), r.left + 4.f, r.top + r.height + 2.f, 12, GRIS);
 
            if (k < 0) {  // registre verrouillé : carte déjà posée
                if (const auto& c = t.getRegistre(p)) drawCarte(w, *c, r, false, true);
            } else if (actif && k < static_cast<int>(selection_.size())) {
                const auto main = j->getMain();
                const int idx = selection_[k];
                if (idx >= 0 && idx < static_cast<int>(main.size())) drawCarte(w, main[idx], r, true, false);
            } else if (!actif) {
                if (const auto& c = t.getRegistre(p)) {
                    if (t.estRevele(p)) drawCarte(w, *c, r, false, false);
                    else {
                        sf::RectangleShape dos({r.width, r.height});
                        dos.setPosition(r.left, r.top);
                        dos.setFillColor(sf::Color(60, 60, 90));
                        w.draw(dos);
                        drawText(w, "?", r.left + r.width / 2.f - 6.f, r.top + r.height / 2.f - 14.f, 28, GRIS);
                    }
                }
            }
        }
 
        if (!actif) return;
 
        // Main (9 cartes ou moins si dégâts)
        const auto main = j->getMain();
        const int n = static_cast<int>(main.size());
        for (int i = 0; i < n; ++i) {
            const bool choisie = std::find(selection_.begin(), selection_.end(), i) != selection_.end();
            drawCarte(w, main[i], rectCarteMain(i, n), choisie, false);
        }
 
        // Bouton valider
        const bool complet = selection_.size() == libres.size();
        const sf::FloatRect b = rectBouton();
        sf::RectangleShape btn({b.width, b.height});
        btn.setPosition(b.left, b.top);
        btn.setFillColor(complet ? sf::Color(40, 160, 70) : sf::Color(70, 70, 70));
        btn.setOutlineThickness(2.f);
        btn.setOutlineColor(BLANC);
        w.draw(btn);
        drawText(w, "Valider (" + std::to_string(selection_.size()) + "/" + std::to_string(libres.size()) + ")",
                 b.left + 18.f, b.top + 14.f, 18, BLANC);
 
        drawText(w, "Choisissez vos cartes puis validez (Entree)", rectRegistre(0).left, rectRegistre(0).top - 54.f, 14, sf::Color(255, 220, 0));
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
    return "assets/background/Title.jpg";
    }
}