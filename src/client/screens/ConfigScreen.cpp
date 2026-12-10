
#include "ConfigScreen.h"
#include "engines/GameEngine.h"
#include "file/file.h"
#include "players/NiveauIA.h"
#include <algorithm>
#include <system_error>
#include <fstream>
#include <iostream>
#include <cmath>
#include "../../../extern/jsoncpp-1.8.0/json/json.h"


namespace screens{
    inline void centerText(sf::Text& text, sf::Vector2f pos) {
        const sf::FloatRect r = text.getLocalBounds();
        text.setOrigin(r.left + r.width / 2.f, r.top + r.height / 2.f);
        text.setPosition(pos);
    }
    namespace {
        constexpr float Y_TITRE   = 90.f;
        constexpr float Y_NOM     = 180.f;
        constexpr float Y_JOUEURS = 250.f;
        constexpr float Y_PLATEAU = 320.f;
        constexpr float Y_ORIENT  = 385.f;
        constexpr float Y_DOCK    = 450.f;
        constexpr float Y_J0      = 540.f;   // premiere ligne joueur
        constexpr float PAS_J     = 65.f;    // espacement entre lignes joueur
        constexpr float COL_GAP   = 100.f;   // espace entre les deux colonnes
        constexpr float COL_W     = 765.f;   // largeur d'une colonne joueur
        constexpr float OFF_CHAMP = 235.f;   // centre du champ nom dans la colonne
        constexpr float OFF_TEXTE = 65.f;    // debut du texte dans le champ nom
        constexpr float Y_LANCER  = 830.f;
        constexpr float Y_RETOUR  = 920.f;
        const sf::Vector2f BTN_PETIT{60.f, 60.f};

        float colonneX(float cx, int index) {
            return (index % 2 == 0) ? (cx - COL_GAP / 2.f - COL_W) : (cx + COL_GAP / 2.f);
        }
        float ligneY(int index) {
            return Y_J0 + static_cast<float>(index / 2) * PAS_J;
        }
        
        const std::array<std::pair<const char*, board::Orientation>, 4> ORIENTATIONS = {{
            {"Nord",  board::Orientation::NORD},
            {"Est",   board::Orientation::EST},
            {"Sud",   board::Orientation::SUD},
            {"Ouest", board::Orientation::OUEST}
        }};
    
        const char* nomNiveau(players::NiveauIA n) {
            switch (n) {
                case players::NiveauIA::Facile:    return "Facile";
                case players::NiveauIA::Moyen:     return "Moyen";
                case players::NiveauIA::Difficile: return "Difficile";
            }
            return "Facile";
        }
        const int cleNiveau(players::NiveauIA n) {
            switch (n) {
                case players::NiveauIA::Facile:    return 0;
                case players::NiveauIA::Moyen:     return 1;
                case players::NiveauIA::Difficile: return 2;
            }
            return 0;
        }
        bool estDockingBay(const std::string& stem) {
            return stem.rfind("Docking_Bay", 0) == 0;
        }
    }
    ConfigScreen::ConfigScreen(engines::AppContext& context)
        : Screen(context),
        cx(context.window.getSize().x / 2.f),
        titre("Configuration de la partie", context.font, 56),
        labelNom("", context.font, 32),
        champNom({600.f, 55.f}),
        labelJoueurs("", context.font, 32),
        labelPlateau("", context.font, 32),
        labelOrientation("", context.font, 32),
        labelDocking("", context.font, 32),
        joueursMoins("-", {cx - 250.f, Y_JOUEURS}, context.font, BTN_PETIT),
        joueursPlus ("+", {cx + 250.f, Y_JOUEURS}, context.font, BTN_PETIT),
        plateauPrec ("<", {cx - 400.f, Y_PLATEAU}, context.font, BTN_PETIT),
        plateauSuiv (">", {cx + 400.f, Y_PLATEAU}, context.font, BTN_PETIT),
        orientationPrec("<", {cx - 400.f, Y_ORIENT}, context.font, BTN_PETIT),
        orientationSuiv(">", {cx + 400.f, Y_ORIENT}, context.font, BTN_PETIT),
        dockingPrec("<", {cx - 400.f, Y_DOCK}, context.font, BTN_PETIT),
        dockingSuiv(">", {cx + 400.f, Y_DOCK}, context.font, BTN_PETIT),
        lancer("Lancer", {cx, Y_LANCER}, context.font),
        retour("Retour", {cx, Y_RETOUR}, context.font) {
    
        // Liste des plateaux et docking bay disponibles
        const file::path& boards_dir = file::path("assets/boards");
        for (const auto& entry : file::file::directory_iterator(boards_dir)) {
            if (entry.is_regular_file() && entry.extension() == ".json") {
                const std::string stem = file::path(entry.string()).stem().string();
                if (estDockingBay(stem)) dockings.push_back(entry.string());
                else                     plateaux.push_back(entry.string());
            }
        }
        std::sort(plateaux.begin(), plateaux.end());
        std::sort(dockings.begin(), dockings.end());
 
        if (!plateaux.empty()) {
            const auto it = std::find(plateaux.begin(), plateaux.end(), current_plateau);
            indexPlateau = (it != plateaux.end()) ? static_cast<std::size_t>(it - plateaux.begin()) : 0;
            current_plateau = plateaux[indexPlateau];
        }
        if (!dockings.empty()) {
            indexDocking = 0;
            current_docking = dockings[indexDocking];
        }
 
        centerText(titre, {cx, Y_TITRE});
 
        champNom.setOrigin(champNom.getSize() / 2.f);
        champNom.setPosition(cx, Y_NOM);
        champNom.setFillColor(sf::Color(30, 30, 30, 200));
        champNom.setOutlineThickness(2.f);
        champNom.setOutlineColor(sf::Color::White);
 
        // Lignes joueurs (2 colonnes)
        for (int i = 0; i < MAX_JOUEURS; ++i) {
            const float x0 = colonneX(cx, i);
            const float y = ligneY(i);
            joueurs[i].nom = "Joueur " + std::to_string(i + 1);
 
            sf::Text lbl("J" + std::to_string(i + 1), context.font, 30);
            centerText(lbl, {x0 + 20.f, y});
            labelsJoueur.push_back(lbl);
 
            sf::RectangleShape champ({360.f, 50.f});
            champ.setOrigin(champ.getSize() / 2.f);
            champ.setPosition(x0 + OFF_CHAMP, y);
            champ.setFillColor(sf::Color(30, 30, 30, 200));
            champ.setOutlineThickness(2.f);
            champ.setOutlineColor(sf::Color::White);
            champsJoueur.push_back(champ);
 
            textesJoueur.emplace_back("", context.font, 28);
 
            casesIA.emplace_back(context.font, sf::Vector2f{140.f, 50.f});
            casesIA.back().setPos({x0 + 500.f, y});
 
            casesNiveau.emplace_back(context.font, sf::Vector2f{180.f, 50.f});
            casesNiveau.back().setPos({x0 + 675.f, y});
        }
 
        refreshLabels();
    }
    
    void ConfigScreen::changeJoueurs(int delta) {
        current_nb_joueurs = std::clamp(current_nb_joueurs + delta, MIN_JOUEURS, MAX_JOUEURS);
        refreshLabels();
    }
    
    void ConfigScreen::changePlateau(int delta) {
        const int n = static_cast<int>(plateaux.size());
        const int i = (static_cast<int>(indexPlateau) + delta + n) % n;
        indexPlateau = static_cast<std::size_t>(i);
        current_plateau = plateaux[indexPlateau];
        refreshLabels();
    }

    void ConfigScreen::changeOrientation(int delta) {
        const int n = static_cast<int>(ORIENTATIONS.size());
        const int i = ((static_cast<int>(indexOrientation) + delta) % n + n) % n;
        indexOrientation = static_cast<std::size_t>(i);
        refreshLabels();
    }
 
    void ConfigScreen::changeDocking(int delta) {
        if (dockings.empty()) return;
        const int n = static_cast<int>(dockings.size());
        const int i = ((static_cast<int>(indexDocking) + delta) % n + n) % n;
        indexDocking = static_cast<std::size_t>(i);
        current_docking = dockings[indexDocking];
        refreshLabels();
    }

void ConfigScreen::launchNewGame() {
        if (name.empty()) name = "nouvelle_course";
        if (plateaux.empty()) {
            std::cerr << "[Erreur] Aucun plateau disponible dans assets/boards" << std::endl;
            return;
        }
        const std::string plateau_name = file::path(current_plateau).stem().string();
        const std::string docking_name = dockings.empty()
            ? std::string("Docking_Bay_1")
            : file::path(current_docking).stem().string();
 
        Json::Value save_data;
        save_data["nb_joueurs"] = current_nb_joueurs;
        save_data["plateau"] = plateau_name;
        save_data["orientation_plateau"] = static_cast<int>(ORIENTATIONS[indexOrientation].second);
        save_data["docking_bay"] = docking_name;
 
        Json::Value liste(Json::arrayValue);
        for (int i = 0; i < current_nb_joueurs; ++i) {
            Json::Value j;
            j["nom"] = joueurs[i].nom.empty() ? "Joueur " + std::to_string(i + 1) : joueurs[i].nom;
            j["ia"] = joueurs[i].ia;
            if (joueurs[i].ia) j["niveau_ia"] = cleNiveau(joueurs[i].niveau);
            liste.append(j);
        }
        save_data["joueurs"] = liste;
 
        file::path file_path = "saves/" + name + ".json";
        std::ofstream file(file_path.string());
 
        if (file.is_open()) {
            Json::StreamWriterBuilder builder;
            builder["indentation"] = "    ";
            file << Json::writeString(builder, save_data);
            file.close();
        } else {
            std::cerr << "Erreur : impossible de créer le fichier " << file_path.string() << std::endl;
        }
        if (ctx.engine.load(file_path)) {
            ctx.goTo(ScreenId::PARTIE);
            return;
        }
        std::cerr << "[Erreur] Sauvegarde absente ou invalide : retour a la configuration" << std::endl;
        ctx.goTo(ScreenId::CONFIGURATION);
    }
    
    void ConfigScreen::refreshLabels() {
        const bool curseur = std::fmod(curseurTimer, 1.f) < 0.5f;
        const std::string c = curseur ? "_" : " ";
 
        labelNom.setString("Partie : " + name + (focus == -1 ? c : ""));
        centerText(labelNom, {cx, Y_NOM});
 
        labelJoueurs.setString("Joueurs : " + std::to_string(current_nb_joueurs));
        centerText(labelJoueurs, {cx, Y_JOUEURS});
 
        labelPlateau.setString("Plateau : " + (current_plateau.empty() ? std::string("-")
                               : file::path(current_plateau).stem().string()));
        centerText(labelPlateau, {cx, Y_PLATEAU});
 
        labelOrientation.setString(std::string("Orientation : ") + ORIENTATIONS[indexOrientation].first);
        centerText(labelOrientation, {cx, Y_ORIENT});
 
        labelDocking.setString("Docking bay : " + (current_docking.empty() ? std::string("-")
                               : file::path(current_docking).stem().string()));
        centerText(labelDocking, {cx, Y_DOCK});
 
        for (int i = 0; i < MAX_JOUEURS; ++i) {
            const float x0 = colonneX(cx, i);
            const float y = ligneY(i);
            textesJoueur[i].setString(joueurs[i].nom + (focus == i ? c : ""));
            const sf::FloatRect r = textesJoueur[i].getLocalBounds();
            textesJoueur[i].setOrigin(r.left, r.top + r.height / 2.f);
            textesJoueur[i].setPosition(x0 + OFF_TEXTE, y);
 
            casesIA[i].setLabel(joueurs[i].ia ? "IA" : "Humain");
            casesNiveau[i].setActive(joueurs[i].ia);
            casesNiveau[i].setLabel(joueurs[i].ia ? nomNiveau(joueurs[i].niveau) : "-");
 
            champsJoueur[i].setOutlineColor(focus == i ? sf::Color::Yellow : sf::Color::White);
        }
        champNom.setOutlineColor(focus == -1 ? sf::Color::Yellow : sf::Color::White);
    }
    
    void ConfigScreen::handleEvent(const sf::Event& event) {
        if (event.type == sf::Event::MouseButtonPressed &&
            event.mouseButton.button == sf::Mouse::Left) {
            const sf::Vector2f p = ctx.window.mapPixelToCoords({event.mouseButton.x, event.mouseButton.y});
            if (joueursMoins.contient(p))    changeJoueurs(-1);
            if (joueursPlus.contient(p))     changeJoueurs(+1);
            if (plateauPrec.contient(p))     changePlateau(-1);
            if (plateauSuiv.contient(p))     changePlateau(+1);
            if (orientationPrec.contient(p)) changeOrientation(-1);
            if (orientationSuiv.contient(p)) changeOrientation(+1);
            if (dockingPrec.contient(p))     changeDocking(-1);
            if (dockingSuiv.contient(p))     changeDocking(+1);
 
            if (champNom.getGlobalBounds().contains(p)) focus = -1;
            for (int i = 0; i < current_nb_joueurs; ++i) {
                if (champsJoueur[i].getGlobalBounds().contains(p)) focus = i;
                if (casesIA[i].contient(p)) joueurs[i].ia = !joueurs[i].ia;
                if (casesNiveau[i].contient(p) && joueurs[i].ia)
                    joueurs[i].niveau = static_cast<players::NiveauIA>((static_cast<int>(joueurs[i].niveau) + 1) % 3);
            }
            refreshLabels();
 
            // Les boutons de navigation en dernier : launchNewGame peut changer d'ecran
            if (lancer.contient(p))       { launchNewGame(); return; }
            if (retour.contient(p))       { ctx.goTo(ScreenId::TITRE); return; }
        }
        if (event.type == sf::Event::TextEntered) {
            const sf::Uint32 c = event.text.unicode;
            const bool nomPartie = (focus < 0);
            std::string& cible = nomPartie ? name : joueurs[focus].nom;
            const std::size_t maxLen = nomPartie ? MAX_NOM : MAX_NOM_JOUEUR;
 
            if (c == 8) {                                   // retour arrière
                if (!cible.empty()) cible.pop_back();
            } else if (cible.size() < maxLen &&
                    ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                     (c >= '0' && c <= '9') || c == '_' || c == '-' ||
                     (!nomPartie && c == ' '))) {
                // le nom de partie sert de nom de fichier : pas d'espaces
                cible += static_cast<char>(c);
            }
            refreshLabels();
        }
        if (event.type == sf::Event::KeyPressed) {
            if (event.key.code == sf::Keyboard::Return) { launchNewGame(); return; }
            if (event.key.code == sf::Keyboard::Escape) { ctx.goTo(ScreenId::TITRE); return; }
            if (event.key.code == sf::Keyboard::Tab) {      // champ suivant
                focus = (focus + 1 >= current_nb_joueurs) ? -1 : focus + 1;
                refreshLabels();
            }
        }
    }
    
    void ConfigScreen::update(float dt) {
        curseurTimer += dt;
        refreshLabels();
 
        const sf::Vector2f m = ctx.window.mapPixelToCoords(sf::Mouse::getPosition(ctx.window));
        for (Bouton* b : {&joueursMoins, &joueursPlus, &plateauPrec, &plateauSuiv,
                          &orientationPrec, &orientationSuiv, &dockingPrec, &dockingSuiv,
                          &lancer, &retour})
            b->setHover(b->contient(m));
 
        for (int i = 0; i < current_nb_joueurs; ++i) {
            casesIA[i].setHover(casesIA[i].contient(m));
            casesNiveau[i].setHover(casesNiveau[i].contient(m));
        }
    }
 
    void ConfigScreen::draw(sf::RenderWindow& window) {
        window.draw(titre);
        window.draw(champNom);
        window.draw(labelNom);
        window.draw(labelJoueurs);
        window.draw(labelPlateau);
        window.draw(labelOrientation);
        window.draw(labelDocking);
        for (int i = 0; i < current_nb_joueurs; ++i) {
            window.draw(labelsJoueur[i]);
            window.draw(champsJoueur[i]);
            window.draw(textesJoueur[i]);
            casesIA[i].draw(window);
            casesNiveau[i].draw(window);
        }
        for (const Bouton* b : {&joueursMoins, &joueursPlus, &plateauPrec, &plateauSuiv,
                                &orientationPrec, &orientationSuiv, &dockingPrec, &dockingSuiv,
                                &lancer, &retour})
            b->draw(window);
    }
 
    std::string ConfigScreen::backgroundPath() const {
        return "assets/background/Conf.jpg";
    }
}
