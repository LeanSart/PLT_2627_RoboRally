#include "RenderEngine.h"
#include "AppContext.h"
#include "GameEngine.h"
#include "screens/Screen.h"
#include "screens/ScreenManager.h"
#include "board/Orientation.h"
#include "board/TypeCase.h"
#include "board/Plateau.h"
#include "board/Case_Plateau.h"
#include "board/ElementCase.h"
#include "board/Robot.h"
#include "players/TableauDeBord.h"
#include "state/GameState.h"
#include "file/file.h"
#include "file/path.h"

#include <algorithm>
#include <iostream>
#include <string>
#include <stdexcept>
#include <cmath>

namespace engines {

    namespace {

        /// CONSTANTES

        // Disposition de la fenetre (1900 x 1000)
        constexpr unsigned int WINDOW_W = 1900;
        constexpr unsigned int WINDOW_H = 1000;

        constexpr float MARGIN = 20.f;       // sert uniquement au calcul de la taille des cases (inchange)
        constexpr float BOARD_MARGIN = 20.f;  // marge entre le plateau et les bords (haut / gauche)
        constexpr float BOARD_AREA_W = 720.f; // largeur de la zone du plateau (a gauche)

        const sf::Vector2f BOARD_ORIGIN{ BOARD_MARGIN + 40.f, BOARD_MARGIN };

        // Tableau de bord à droite
        constexpr float DASH_X   = BOARD_MARGIN + BOARD_AREA_W + 100.f;
        constexpr float DASH_TOP = BOARD_MARGIN; // aligne avec le haut du plateau

        constexpr float HT_WIDTH         = 80.f;  // icone hors-tension (carree)
        constexpr float LIFE_WIDTH       = 300.f; // icone des vies (300 x 60)
        constexpr float LIFE_OFFSET_X    = 300.f;
        constexpr float LIFE_OFFSET_Y    = 10.f;
        constexpr int   MAX_LIVES        = 3;
        constexpr int   MAX_DAMAGE       = 10;
        constexpr float WARN_SIZE        = 60.f; // icones de degats ~ taille d'une case
        constexpr float WARN_GAP         = 12.f;
        constexpr float WARN_OFFSET_Y    = 130.f;

        // En cas de texture manquante dans un sprite
        constexpr unsigned int FALLBACK_SIZE = 300;
        constexpr unsigned int FALLBACK_TILE = 50;


        /// UTILITAIRES

        // Taille d'une case : le plateau entier doit tenir dans sa zone
        float computeCellSize(const board::Plateau& plateau) {
            const size_t rows = plateau.Grille.size();
            const size_t cols = rows > 0 ? plateau.Grille[0].size() : 0;
            if (rows == 0 || cols == 0) return 75.f;

            const float maxW = BOARD_AREA_W / static_cast<float>(cols);
            const float maxH = (static_cast<float>(WINDOW_H) - 2.f * MARGIN) / static_cast<float>(rows);
            return std::min(maxW, maxH);
        }

        // Redimensionne le sprite en carre de 'size' pixels et centre son origine
        void fitSprite(sf::Sprite& sprite, float size) {
            const sf::FloatRect b = sprite.getLocalBounds();
            if (b.width <= 0.f || b.height <= 0.f) return;
            sprite.setOrigin(b.width / 2.f, b.height / 2.f);
            sprite.setScale(size / b.width, size / b.height);
        }

        // Redimensionne le sprite pour qu'il fasse 'width' pixels de large (ratio conserve)
        void fitSpriteWidth(sf::Sprite& sprite, float width) {
            const sf::FloatRect b = sprite.getLocalBounds();
            if (b.width <= 0.f) return;
            const float k = width / b.width;
            sprite.setScale(k, k);
        }

        // Chemin de la texture associee a un type de case (nullptr si inconnu)
        const char* texturePath(board::TypeCase type) {
            using board::TypeCase;
            switch (type) {
                case TypeCase::CASE_SIMPLE:                return "assets/floor/plain.png";
                case TypeCase::MUR:                        return "assets/wall/WallN.png";
                case TypeCase::REPAIR_SITE_SIMPLE:         return "assets/wrench/repair1.png";
                case TypeCase::REPAIR_SITE_DOUBLE:         return "assets/wrench/repair2.png";
                case TypeCase::CONV_SIMPLE_STRAIGHT:       return "assets/floor/Conv/yellow/ConvSN.png";
                case TypeCase::CONV_SIMPLE_RIGHT:          return "assets/floor/Conv/yellow/ConvSE.png";
                case TypeCase::CONV_SIMPLE_LEFT:           return "assets/floor/Conv/yellow/ConvSW.png";
                case TypeCase::CONV_SIMPLE_STRAIGHT_RIGHT: return "assets/floor/Conv/yellow/ConvSEN.png";
                case TypeCase::CONV_SIMPLE_STRAIGHT_LEFT:  return "assets/floor/Conv/yellow/ConvSWN.png";
                case TypeCase::CONV_DOUBLE_STRAIGHT:       return "assets/floor/Conv/blue/ConvB_SN.png";
                case TypeCase::CONV_DOUBLE_RIGHT:          return "assets/floor/Conv/blue/ConvB_SE.png";
                case TypeCase::CONV_DOUBLE_LEFT:           return "assets/floor/Conv/blue/ConvB_SW.png";
                case TypeCase::CONV_DOUBLE_STRAIGHT_RIGHT: return "assets/floor/Conv/blue/ConvB_SEN.png";
                case TypeCase::CONV_DOUBLE_STRAIGHT_LEFT:  return "assets/floor/Conv/blue/ConvB_SWN.png";
                case TypeCase::GEAR_RIGHT:                 return "assets/cogwheel/CogGreen.png";
                case TypeCase::GEAR_LEFT:                  return "assets/cogwheel/CogRed.png";
                case TypeCase::PUSHER_EVEN:                return "assets/pusher/1.png";
                case TypeCase::PUSHER_ODD:                 return "assets/pusher/6.png";
                case TypeCase::LASER_SIMPLE:               return "assets/laser/LaserStartD.png";
                case TypeCase::LASER_DOUBLE:               return "assets/laser/LaserDStartD.png";
                case TypeCase::LASER_TRIPLE:               return "assets/laser/LaserTStartD.png";
                case TypeCase::WELL:                       return "assets/floor/hole.png";
                case TypeCase::START_DOCK_1:               return "assets/startposition/1.png";
                case TypeCase::START_DOCK_2:               return "assets/startposition/2.png";
                case TypeCase::START_DOCK_3:               return "assets/startposition/3.png";
                case TypeCase::START_DOCK_4:               return "assets/startposition/4.png";
                case TypeCase::START_DOCK_5:               return "assets/startposition/5.png";
                case TypeCase::START_DOCK_6:               return "assets/startposition/6.png";
                case TypeCase::START_DOCK_7:               return "assets/startposition/7.png";
                case TypeCase::START_DOCK_8:               return "assets/startposition/8.png";
                default:                                   return nullptr;
            }
        }

        // Angle de rotation (en degres) correspondant a une orientation
        float rotationFor(board::Orientation o) {
            using board::Orientation;
            switch (o) {
                case Orientation::EST:   return 90.f;
                case Orientation::SUD:   return 180.f;
                case Orientation::OUEST: return 270.f;
                default:                 return 0.f;
            }
        }

        // Image de remplacement (damier magenta / noir) quand un asset est introuvable
        sf::Image makeFallbackImage() {
            sf::Image image;
            image.create(FALLBACK_SIZE, FALLBACK_SIZE);
            for (unsigned int y = 0; y < FALLBACK_SIZE; ++y) {
                for (unsigned int x = 0; x < FALLBACK_SIZE; ++x) {
                    const bool magenta = ((x / FALLBACK_TILE) + (y / FALLBACK_TILE)) % 2 == 0;
                    image.setPixel(x, y, magenta ? sf::Color::Magenta : sf::Color::Black);
                }
            }
            return image;
        }

        // Chemin de l'icone de degats numero 'i' (0 = rouge, puis jaunes, puis blanches)
        std::string damageIconPath(int i, int activeCount) {
            if (i >= activeCount) return "assets/dashboard/warning/white.png";
            return i == 0 ? "assets/dashboard/warning/red.png" : "assets/dashboard/warning/yellow.png";
        }

        void fitSpriteContain(sf::Sprite& sprite, float size) {
            const sf::FloatRect b = sprite.getLocalBounds();
            if (b.width <= 0.f || b.height <= 0.f) return;
            sprite.setOrigin(b.width / 2.f, b.height / 2.f);
            const float scale = size / std::max(b.width, b.height);
            sprite.setScale(scale, scale);
        }

    } // namespace


    void RenderEngine::renderPlateau(const board::Plateau& plateau, float cell_size) {
        float PosY = BOARD_ORIGIN.y + cell_size / 2.f; // centre de la case
        for (const auto& row : plateau.Grille) {
            float PosX = BOARD_ORIGIN.x + cell_size / 2.f;
            for (const auto& cell : row) {
                for (const auto& elem : cell.getElements()) {
                    const char* path = texturePath(elem.type);
                    if (!path) continue; // type de case sans texture : rien a dessiner
                    sf::Sprite sprite = renderSprite(path);
                    fitSprite(sprite, cell_size); // Taille = une case (origine centree)
                    sprite.setPosition(PosX, PosY);
                    sprite.setRotation(rotationFor(elem.orientation));
                    window.draw(sprite);
                }
                PosX += cell_size;
            }
            PosY += cell_size;
        }
    }

    void RenderEngine::renderArchive(const board::Robot& robot, float cell_size) {
        sf::Sprite arc = renderSprite("assets/archive/red.png"); //A modifier
        fitSpriteContain(arc, cell_size);
        arc.setPosition(BOARD_ORIGIN.x + robot.getArchive().PosX * cell_size + cell_size / 2.f, BOARD_ORIGIN.y + robot.getArchive().PosY * cell_size + cell_size / 2.f);
        window.draw(arc);
    }

    void RenderEngine::renderDrapeau(const board::Drapeau& flag, float cell_size){
        sf::Sprite flg = renderSprite("assets/flags/Flag" + std::to_string(flag.id) +".png");
        fitSpriteContain(flg, cell_size);
        flg.setPosition(BOARD_ORIGIN.x + flag.pos.PosX * cell_size + cell_size / 2.f, BOARD_ORIGIN.y + flag.pos.PosY * cell_size + cell_size / 2.f);
        window.draw(flg);
    }

    void RenderEngine::renderTableau_2_bord(const players::TableauDeBord& t2b) {
        // Points de degats : 10 icones (rouge, jaunes, puis blanches)
        const int activeDamage = MAX_DAMAGE - t2b.getDegats();
        if (activeDamage >= 0 && activeDamage <= MAX_DAMAGE) {
            float posX = DASH_X;
            for (int i = 0; i < MAX_DAMAGE; ++i) {
                sf::Sprite icon = renderSprite(damageIconPath(i, activeDamage));
                fitSprite(icon, WARN_SIZE);
                icon.setPosition(posX + WARN_SIZE / 2.f, DASH_TOP + WARN_OFFSET_Y + WARN_SIZE / 2.f);
                window.draw(icon);
                posX += WARN_SIZE + WARN_GAP;
            }
        }

        // Hors-tension
        sf::Sprite hors = renderSprite(
            t2b.horsTensionActif
                ? "assets/dashboard/hors-tension/activate.jpg"
                : "assets/dashboard/hors-tension/desactivate.jpg"
        );
        fitSpriteWidth(hors, HT_WIDTH);
        hors.setPosition(DASH_X, DASH_TOP);
        window.draw(hors);

        // Points de vie
        const int lives = t2b.getVies();
        if (lives >= 0 && lives <= MAX_LIVES) {
            sf::Sprite life = renderSprite("assets/dashboard/lifepoints/" + std::to_string(lives) + "lives.png");
            fitSpriteWidth(life, LIFE_WIDTH);
            life.setPosition(DASH_X + LIFE_OFFSET_X, DASH_TOP + LIFE_OFFSET_Y);
            window.draw(life);
        }

        //main
    }

    void RenderEngine::renderRobot(const board::Robot& robot, float cell_size) {
        sf::Sprite rbt = renderSprite("assets/robots/Robot" + std::to_string(robot.getIdJoueur()) + ".png");
        fitSpriteContain(rbt, cell_size);
        const board::Position pos = robot.getPosition();
        rbt.setPosition(
            BOARD_ORIGIN.x + static_cast<float>(pos.PosX) * cell_size + cell_size / 2.f,
            BOARD_ORIGIN.y + static_cast<float>(pos.PosY) * cell_size + cell_size / 2.f
        );
        rbt.setRotation(rotationFor(robot.getDirection()));
        window.draw(rbt);
    }

    sf::Sprite RenderEngine::renderSprite(file::path assetfile) {
        std::string path = assetfile.string();

        auto [it, inserted] = textureCache.try_emplace(path);
        sf::Texture& texture = it->second;

        if (inserted) {
            const bool exists = file::file::is_regular_file(assetfile);
            if (!exists) {
                std::cerr << "[Erreur] Impossible de trouver le fichier : " << assetfile.string() << std::endl;
                texture.loadFromImage(makeFallbackImage());
            } else if (!texture.loadFromFile(path)) {
                std::cerr << "[Erreur SFML] Impossible de charger l'image : " << assetfile.string() << std::endl;
                texture.loadFromImage(makeFallbackImage());
            }
            texture.setSmooth(true);   // lissage : evite l'effet de damier a la reduction
            texture.generateMipmap();
        }

        sf::Sprite sprite;
        sprite.setTexture(texture);
        return sprite;
    }

    void RenderEngine::run() {
        try {
            window.create(sf::VideoMode(WINDOW_W, WINDOW_H), "PLT : RoboRally", sf::Style::Titlebar | sf::Style::Close);
            window.setFramerateLimit(60);

            sf::Font font;
            const char* fontPath = "assets/fonts/ROBO.ttf";
            if (!font.loadFromFile(fontPath))
                throw std::runtime_error(std::string("Impossible de charger la police : ") + fontPath);
            
            sf::Text debugText;
            debugText.setFont(font);
            debugText.setCharacterSize(16);
            debugText.setFillColor(sf::Color::Red);
            debugText.setPosition(10.f, 20.f);

            GameEngine engine(state::GameState{});
            AppContext ctx{window, font, *this, engine};
            screens::ScreenManager screens(ctx);
            sf::Clock clock;

            while (window.isOpen() && !screens.isFinished()) {
                sf::Event event{};
                while (window.pollEvent(event)) {
                    if (event.type == sf::Event::Closed) {
                        window.close();
                        break;
                    }
                    screens.handleEvent(event);
                }
                if (!window.isOpen()) break;

                screens.update(clock.restart().asSeconds());
                screens.draw(window);

                        // Position pixel dans la fenêtre
                sf::Vector2i pixelPos = sf::Mouse::getPosition(window);
                // 3. Mettre à jour le texte de debug
                debugText.setString(
                    "Souris (Fenetre): " + std::to_string(pixelPos.x) + ", " + std::to_string(pixelPos.y) + "\n"
                );
                window.draw(debugText);

                window.display();
                screens.applyTransition(); // changement d'ecran applique en fin de frame
            }
            if (window.isOpen()) window.close();
        } catch (const std::exception& e) {
            std::cerr << "Erreur : " << e.what() << "\n";
        }
    }

    sf::Vector2f cellCenter(board::Position p, float cell_size) {
        return {
            BOARD_ORIGIN.x + (static_cast<float>(p.PosX) + 0.5f) * cell_size,
            BOARD_ORIGIN.y + (static_cast<float>(p.PosY) + 0.5f) * cell_size
        };
    }

    board::Orientation orientationOpposee(board::Orientation o) {
        switch (o) {
            case board::Orientation::NORD:  return board::Orientation::SUD;
            case board::Orientation::EST:   return board::Orientation::OUEST;
            case board::Orientation::SUD:   return board::Orientation::NORD;
            case board::Orientation::OUEST: return board::Orientation::EST;
        }
        return board::Orientation::NORD;
    }

    sf::Vector2f dirOffset(board::Orientation o, float dist) {
        switch (o) {
            case board::Orientation::NORD:  return {0.f, -dist};
            case board::Orientation::EST:   return {dist, 0.f};
            case board::Orientation::SUD:   return {0.f, dist};
            case board::Orientation::OUEST: return {-dist, 0.f};
        }
        return {0.f, 0.f};
    }

    void drawLaserBeam(sf::RenderWindow& window, sf::Vector2f p1, sf::Vector2f p2) {
        constexpr float LASER_WIDTH = 5.f;
        const float dx = std::abs(p2.x - p1.x);
        const float dy = std::abs(p2.y - p1.y);
        if (dx <= 0.f && dy <= 0.f) return;

        sf::RectangleShape beam;
        if (dx >= dy) {
            beam.setSize({dx, LASER_WIDTH});
            beam.setPosition(std::min(p1.x, p2.x), p1.y - LASER_WIDTH / 2.f);
        } else {
            beam.setSize({LASER_WIDTH, dy});
            beam.setPosition(p1.x - LASER_WIDTH / 2.f, std::min(p1.y, p2.y));
        }
        beam.setFillColor(sf::Color::Red);
        window.draw(beam);
    }

    void drawLaserBeams(sf::RenderWindow& window, sf::Vector2f p1, sf::Vector2f p2,
                        board::Orientation dir, int count, float cell_size) {
        if (count <= 1) {
            drawLaserBeam(window, p1, p2);
            return;
        }

        auto perp = [&](float d) -> sf::Vector2f {
            if (dir == board::Orientation::NORD || dir == board::Orientation::SUD) {
                return {d, 0.f};
            }
            return {0.f, d};
        };

        if (count == 2) {
            const float off = 0.14f * cell_size;
            drawLaserBeam(window, p1 - perp(off), p2 - perp(off));
            drawLaserBeam(window, p1 + perp(off), p2 + perp(off));
        } else {
            const float off = 0.24f * cell_size;
            drawLaserBeam(window, p1 - perp(off), p2 - perp(off));
            drawLaserBeam(window, p1, p2);
            drawLaserBeam(window, p1 + perp(off), p2 + perp(off));
        }
    }

    void renderLasers(sf::RenderWindow& window, const state::GameState& state, float cell_size) {
        if (state.etatTour != state::EtatTour::EXECUTION_PHASES ||
            state.etatPhase != state::EtatPhase::ETAPE_D_TIRS_LASERS) {
            return;
        }

        const int w = state.plateau.getLargeur();
        const int h = state.plateau.getHauteur();

        // lasers statiques du plateau (simple, double, triple)
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                board::Position pos{x, y};
                if (auto laser = state.plateau.getCase(pos).getLaser()) {
                    const board::Orientation dir = orientationOpposee(laser->orientation);
                    const int count = (laser->type == board::TypeCase::LASER_SIMPLE) ? 1
                                    : (laser->type == board::TypeCase::LASER_DOUBLE ? 2 : 3);

                    const sf::Vector2f start = cellCenter(pos, cell_size) - dirOffset(dir, 0.5f * cell_size);
                    sf::Vector2f end = cellCenter(pos, cell_size) + dirOffset(dir, 0.5f * cell_size);

                    board::Position cur = pos;
                    while (state.plateau.estDansLimites(cur)) {
                        if (state.getRobotEn(cur) != nullptr) {
                            end = cellCenter(cur, cell_size);
                            break;
                        }
                        if (state.plateau.passageBloque(cur, dir)) {
                            end = cellCenter(cur, cell_size) + dirOffset(dir, 0.5f * cell_size);
                            break;
                        }
                        board::Position next = cur.avancer(dir);
                        if (!state.plateau.estDansLimites(next)) {
                            end = cellCenter(cur, cell_size) + dirOffset(dir, 0.5f * cell_size);
                            break;
                        }
                        cur = next;
                    }
                    drawLaserBeams(window, start, end, dir, count, cell_size);
                }
            }
        }

        // lasers des robots actifs (1 faisceau)
        for (const auto& j : state.joueurs) {
            const auto r = j.getRobot();
            const auto t = j.getTableau();
            if (j.estElimine() || r.estDetruit() || t.horsTensionActif) continue;

            board::Position depart = r.getPosition();
            const board::Orientation dir = r.getDirection();
            if (state.plateau.passageBloque(depart, dir)) continue;

            const sf::Vector2f start = cellCenter(depart, cell_size);
            sf::Vector2f end = cellCenter(depart, cell_size) + dirOffset(dir, 0.5f * cell_size);

            board::Position cur = depart.avancer(dir);
            while (state.plateau.estDansLimites(cur)) {
                if (state.getRobotEn(cur) != nullptr) {
                    end = cellCenter(cur, cell_size);
                    break;
                }
                if (state.plateau.passageBloque(cur, dir)) {
                    end = cellCenter(cur, cell_size) + dirOffset(dir, 0.5f * cell_size);
                    break;
                }
                board::Position next = cur.avancer(dir);
                if (!state.plateau.estDansLimites(next)) {
                    end = cellCenter(cur, cell_size) + dirOffset(dir, 0.5f * cell_size);
                    break;
                }
                cur = next;
            }
            drawLaserBeams(window, start, end, dir, 1, cell_size);
        }
    }

    void RenderEngine::update(GameEngine& engine) {
        board::Plateau plateau = engine.getGameState().plateau;
        const auto& state = engine.getGameState();
        const float cell_size = computeCellSize(plateau);
        renderPlateau(plateau, cell_size);
        renderLasers(window, state, cell_size);
        std::vector<board::Drapeau> drapeaux = engine.getGameState().plateau.Drapeaux;
        for (auto& d : drapeaux) {
            renderDrapeau(d, cell_size);
        }
        std::vector<players::Joueur> joueurs = engine.getGameState().joueurs; 
        for(auto& j : joueurs){
            renderRobot(j.getRobot(), cell_size);
            renderArchive(j.getRobot(), cell_size);
            renderTableau_2_bord(j.getTableau()); //A modifier selon GameState
        }
    }
} // namespace engines