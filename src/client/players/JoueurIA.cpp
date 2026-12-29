#include "JoueurIA.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numeric>
#include <optional>
#include <queue>
#include <random>
#include <unordered_map>
#include <utility>
#include <vector>

namespace ia {

    namespace {

        board::Orientation orientationOpposee(board::Orientation d) {
            switch (d) {
                case board::Orientation::NORD:  return board::Orientation::SUD;
                case board::Orientation::EST:   return board::Orientation::OUEST;
                case board::Orientation::SUD:   return board::Orientation::NORD;
                case board::Orientation::OUEST: return board::Orientation::EST;
            }
            return board::Orientation::NORD;
        }

        board::Orientation directionSortieTapis(const board::ElementCase& tapis) {
            int delta = 0;
            switch (tapis.type) {
                case board::TypeCase::CONV_SIMPLE_RIGHT:
                case board::TypeCase::CONV_DOUBLE_RIGHT:
                    delta = +1;
                    break;
                case board::TypeCase::CONV_SIMPLE_LEFT:
                case board::TypeCase::CONV_DOUBLE_LEFT:
                    delta = -1;
                    break;
                default:
                    delta = 0;
                    break;
            }
            const int idx = (static_cast<int>(tapis.orientation) + delta + 4) % 4;
            return static_cast<board::Orientation>(idx);
        }

        bool aUnMur(const board::Case_Plateau& c, board::Orientation dir) {
            for (const auto& e : c.getElements()) {
                if (e.type == board::TypeCase::MUR && e.orientation == dir) return true;
            }
            return false;
        }

        bool passageBloque(const board::Plateau& plateau, board::Position depart, board::Orientation dir) {
            if (plateau.estDansLimites(depart) && aUnMur(plateau.Grille[depart.PosY][depart.PosX], dir)) {
                return true;
            }
            board::Position voisine = depart.avancer(dir);
            if (plateau.estDansLimites(voisine) &&
                aUnMur(plateau.Grille[voisine.PosY][voisine.PosX], orientationOpposee(dir))) {
                return true;
            }
            return false;
        }

        bool estPuits(const board::Case_Plateau& c) {
            for (const auto& e : c.getElements()) {
                if (e.type == board::TypeCase::WELL) return true;
            }
            return false;
        }

        std::optional<board::ElementCase> trouverTapis(const board::Case_Plateau& c) {
            for (const auto& e : c.getElements()) {
                if (e.type >= board::TypeCase::CONV_SIMPLE_STRAIGHT &&
                    e.type <= board::TypeCase::CONV_DOUBLE_STRAIGHT_LEFT) {
                    return e;
                }
            }
            return std::nullopt;
        }

        std::optional<board::ElementCase> trouverRepoussoir(const board::Case_Plateau& c, int phaseCourante) {
            const bool estImpair = (phaseCourante % 2 == 1);
            for (const auto& e : c.getElements()) {
                if (e.type == board::TypeCase::PUSHER_ODD && estImpair) return e;
                if (e.type == board::TypeCase::PUSHER_EVEN && !estImpair) return e;
            }
            return std::nullopt;
        }

        std::optional<board::ElementCase> trouverEngrenage(const board::Case_Plateau& c) {
            for (const auto& e : c.getElements()) {
                if (e.type == board::TypeCase::GEAR_RIGHT || e.type == board::TypeCase::GEAR_LEFT) {
                    return e;
                }
            }
            return std::nullopt;
        }

        void simulerTapis(const board::Plateau& plateau, board::Robot& robot, bool expressSeulement) {
            if (robot.estDetruit()) return;
            board::Position posAct = robot.getPosition();
            if (!plateau.estDansLimites(posAct)) {
                robot.detruire();
                return;
            }

            const auto tapis = trouverTapis(plateau.Grille[posAct.PosY][posAct.PosX]);
            if (!tapis) return;

            const bool estExpress = (tapis->type >= board::TypeCase::CONV_DOUBLE_STRAIGHT &&
                                     tapis->type <= board::TypeCase::CONV_DOUBLE_STRAIGHT_LEFT);
            const bool estSimple = (tapis->type >= board::TypeCase::CONV_SIMPLE_STRAIGHT &&
                                    tapis->type <= board::TypeCase::CONV_SIMPLE_STRAIGHT_LEFT);
            if (!(expressSeulement ? estExpress : (estExpress || estSimple))) return;

            const board::Orientation dirSortie = directionSortieTapis(*tapis);
            if (passageBloque(plateau, posAct, dirSortie)) return;

            const board::Position cible = posAct.avancer(dirSortie);
            robot.setPosition(cible);

            if (!plateau.estDansLimites(cible) || estPuits(plateau.Grille[cible.PosY][cible.PosX])) {
                robot.detruire();
                return;
            }

            if (const auto tapisCible = trouverTapis(plateau.Grille[cible.PosY][cible.PosX])) {
                int rot = 0;
                switch (tapisCible->type) {
                    case board::TypeCase::CONV_SIMPLE_RIGHT:
                    case board::TypeCase::CONV_DOUBLE_RIGHT:
                        rot = +1;
                        break;
                    case board::TypeCase::CONV_SIMPLE_LEFT:
                    case board::TypeCase::CONV_DOUBLE_LEFT:
                        rot = -1;
                        break;
                    case board::TypeCase::CONV_SIMPLE_STRAIGHT_RIGHT:
                    case board::TypeCase::CONV_DOUBLE_STRAIGHT_RIGHT:
                        if (dirSortie != tapisCible->orientation) rot = +1;
                        break;
                    case board::TypeCase::CONV_SIMPLE_STRAIGHT_LEFT:
                    case board::TypeCase::CONV_DOUBLE_STRAIGHT_LEFT:
                        if (dirSortie != tapisCible->orientation) rot = -1;
                        break;
                    default:
                        break;
                }
                if (rot != 0) robot.tourner(rot);
            }
        }

        bool simulerPas(const board::Plateau& plateau, board::Robot& robot, board::Orientation dir) {
            board::Position depart = robot.getPosition();
            if (passageBloque(plateau, depart, dir)) return false;

            const board::Position cible = depart.avancer(dir);
            robot.setPosition(cible);
            if (!plateau.estDansLimites(cible) || estPuits(plateau.Grille[cible.PosY][cible.PosX])) {
                robot.detruire();
            }
            return true;
        }

        void simulerCarte(const board::Plateau& plateau, board::Robot& robot, players::TypeMouvement type) {
            switch (type) {
                case players::TypeMouvement::TOURNER_A_DROITE:
                    robot.tourner(+1);
                    break;
                case players::TypeMouvement::TOURNER_A_GAUCHE:
                    robot.tourner(-1);
                    break;
                case players::TypeMouvement::DEMI_TOUR:
                    robot.tourner(+2);
                    break;
                case players::TypeMouvement::RECULER_1_CASE:
                    simulerPas(plateau, robot, orientationOpposee(robot.getDirection()));
                    break;
                case players::TypeMouvement::AVANCER_1_CASE:
                case players::TypeMouvement::AVANCER_2_CASES:
                case players::TypeMouvement::AVANCER_3_CASES: {
                    const int steps = (type == players::TypeMouvement::AVANCER_1_CASE) ? 1
                                    : (type == players::TypeMouvement::AVANCER_2_CASES ? 2 : 3);
                    for (int s = 0; s < steps && !robot.estDetruit(); ++s) {
                        if (!simulerPas(plateau, robot, robot.getDirection())) break;
                    }
                    break;
                }
            }
        }

        int distanceManhattan(board::Position a, board::Position b) {
            return std::abs(a.PosX - b.PosX) + std::abs(a.PosY - b.PosY);
        }

        int bonusAlignement(const board::Robot& robot, board::Position cible) {
            const board::Position pos = robot.getPosition();
            switch (robot.getDirection()) {
                case board::Orientation::NORD:  return (cible.PosY < pos.PosY) ? 1 : 0;
                case board::Orientation::SUD:   return (cible.PosY > pos.PosY) ? 1 : 0;
                case board::Orientation::EST:   return (cible.PosX > pos.PosX) ? 1 : 0;
                case board::Orientation::OUEST: return (cible.PosX < pos.PosX) ? 1 : 0;
            }
            return 0;
        }

        struct ScoreSimulation {
            bool aToucheDrapeau = false;
            bool estDetruit = false;
            int phaseDrapeau = 6;
            int distance = std::numeric_limits<int>::max();
            int alignement = 0;
        };

        bool estMeilleurScore(const ScoreSimulation& a, const ScoreSimulation& b) {
            if (a.aToucheDrapeau != b.aToucheDrapeau) return a.aToucheDrapeau;
            if (a.estDetruit != b.estDetruit) return !a.estDetruit;
            if (a.aToucheDrapeau && a.phaseDrapeau != b.phaseDrapeau) return a.phaseDrapeau < b.phaseDrapeau;
            if (a.distance != b.distance) return a.distance < b.distance;
            return a.alignement > b.alignement;
        }

        ScoreSimulation evaluerCombinaison(const board::Plateau& plateau,
                                           const board::Robot& robotInitial,
                                           const players::TableauDeBord& t2b,
                                           const std::vector<players::CarteProgramme>& mainJ,
                                           const std::array<int, 5>& indices,
                                           board::Position cibleDrapeau,
                                           std::optional<board::Position> drapeauSuivant) {
            board::Robot robot = robotInitial;
            ScoreSimulation score;

            for (int phaseIdx = 0; phaseIdx < 5 && !robot.estDetruit(); ++phaseIdx) {
                std::optional<players::CarteProgramme> carte;
                if (t2b.estVerrouille(phaseIdx)) {
                    carte = t2b.getRegistre(phaseIdx);
                } else if (indices[phaseIdx] >= 0 && indices[phaseIdx] < static_cast<int>(mainJ.size())) {
                    carte = mainJ[indices[phaseIdx]];
                }

                // Etape B : deplacement du robot selon la carte
                if (carte.has_value()) {
                    simulerCarte(plateau, robot, carte->type);
                }
                if (robot.estDetruit()) break;

                // Etape C : activation des elements du plateau (meme ordre que GameEngine)
                const int phaseCourante = phaseIdx + 1;
                simulerTapis(plateau, robot, true);
                simulerTapis(plateau, robot, false);

                if (!robot.estDetruit() && plateau.estDansLimites(robot.getPosition())) {
                    const board::Position pos = robot.getPosition();
                    if (const auto rep = trouverRepoussoir(plateau.Grille[pos.PosY][pos.PosX], phaseCourante)) {
                        simulerPas(plateau, robot, rep->orientation);
                    }
                }
                if (!robot.estDetruit() && plateau.estDansLimites(robot.getPosition())) {
                    const board::Position pos = robot.getPosition();
                    if (const auto eng = trouverEngrenage(plateau.Grille[pos.PosY][pos.PosX])) {
                        robot.tourner(eng->type == board::TypeCase::GEAR_RIGHT ? +1 : -1);
                    }
                }
                if (robot.estDetruit()) break;

                // Etape E : verification du drapeau cible
                const board::Position posFinPhase = robot.getPosition();
                if (!score.aToucheDrapeau &&
                    posFinPhase.PosX == cibleDrapeau.PosX &&
                    posFinPhase.PosY == cibleDrapeau.PosY) {
                    score.aToucheDrapeau = true;
                    score.phaseDrapeau = phaseCourante;
                }
            }

            score.estDetruit = robot.estDetruit();
            if (score.aToucheDrapeau) {
                if (drapeauSuivant.has_value() && !score.estDetruit) {
                    score.distance = distanceManhattan(robot.getPosition(), *drapeauSuivant);
                    score.alignement = bonusAlignement(robot, *drapeauSuivant);
                } else {
                    score.distance = 0;
                    score.alignement = 0;
                }
            } else {
                score.distance = distanceManhattan(robot.getPosition(), cibleDrapeau);
                score.alignement = score.estDetruit ? 0 : bonusAlignement(robot, cibleDrapeau);
            }
            return score;
        }

        void explorerCombinaisons(int posLibre,
                                  int nbRestantes,
                                  const std::vector<int>& registresLibres,
                                  const std::vector<int>& dispo,
                                  std::vector<bool>& utilise,
                                  std::array<int, 5>& courant,
                                  std::array<int, 5>& meilleurIndices,
                                  ScoreSimulation& meilleurScore,
                                  bool& aMeilleur,
                                  const board::Plateau& plateau,
                                  const board::Robot& robotInitial,
                                  const players::TableauDeBord& t2b,
                                  const std::vector<players::CarteProgramme>& mainJ,
                                  board::Position cibleDrapeau,
                                  std::optional<board::Position> drapeauSuivant) {
            if (posLibre == static_cast<int>(registresLibres.size()) || nbRestantes == 0) {
                const ScoreSimulation score = evaluerCombinaison(
                    plateau, robotInitial, t2b, mainJ, courant, cibleDrapeau, drapeauSuivant
                );
                if (!aMeilleur || estMeilleurScore(score, meilleurScore)) {
                    meilleurScore = score;
                    meilleurIndices = courant;
                    aMeilleur = true;
                }
                return;
            }

            const int reg = registresLibres[posLibre];
            for (std::size_t i = 0; i < dispo.size(); ++i) {
                if (utilise[i]) continue;
                utilise[i] = true;
                courant[reg] = dispo[i];
                explorerCombinaisons(
                    posLibre + 1, nbRestantes - 1, registresLibres, dispo, utilise,
                    courant, meilleurIndices, meilleurScore, aMeilleur,
                    plateau, robotInitial, t2b, mainJ, cibleDrapeau, drapeauSuivant
                );
                utilise[i] = false;
            }
            courant[reg] = -1;
        }

        // ==================== Helpers specifiques a l'IA Difficile ====================

        constexpr int INF_DIST = std::numeric_limits<int>::max() / 4;

        bool estSiteReparation(const board::Case_Plateau& c) {
            for (const auto& e : c.getElements()) {
                if (e.type == board::TypeCase::REPAIR_SITE_SIMPLE ||
                    e.type == board::TypeCase::REPAIR_SITE_DOUBLE) {
                    return true;
                }
            }
            return false;
        }

        std::optional<board::ElementCase> trouverLaser(const board::Case_Plateau& c) {
            for (const auto& e : c.getElements()) {
                if (e.type == board::TypeCase::LASER_SIMPLE ||
                    e.type == board::TypeCase::LASER_DOUBLE ||
                    e.type == board::TypeCase::LASER_TRIPLE) {
                    return e;
                }
            }
            return std::nullopt;
        }

        std::vector<std::vector<int>> calculerCarteLasers(const board::Plateau& plateau) {
            const int h = plateau.getHauteur();
            const int w = plateau.getLargeur();
            std::vector<std::vector<int>> degats(h, std::vector<int>(w, 0));

            for (int y = 0; y < h; ++y) {
                for (int x = 0; x < w; ++x) {
                    const auto laser = trouverLaser(plateau.Grille[y][x]);
                    if (!laser) continue;

                    const int puissance = (laser->type == board::TypeCase::LASER_SIMPLE) ? 1
                                        : (laser->type == board::TypeCase::LASER_DOUBLE ? 2 : 3);
                    const board::Orientation dir = orientationOpposee(laser->orientation);
                    board::Position cur{x, y};
                    while (plateau.estDansLimites(cur)) {
                        degats[cur.PosY][cur.PosX] += puissance;
                        if (passageBloque(plateau, cur, dir)) break;
                        cur = cur.avancer(dir);
                    }
                }
            }
            return degats;
        }

        // Dijkstra inverse sur l'espace d'etats (x, y, orientation) vers la case cible.
        // Retourne la distance minimale (en actions elementaires) depuis chaque (x, y, dir).
        class CarteDijkstra {
        public:
            int largeur = 0;
            int hauteur = 0;
            std::vector<int> dist; // index = ((y * largeur) + x) * 4 + dir

            int get(board::Position pos, board::Orientation dir) const {
                if (pos.PosX < 0 || pos.PosX >= largeur || pos.PosY < 0 || pos.PosY >= hauteur) {
                    return INF_DIST;
                }
                return dist[((pos.PosY * largeur) + pos.PosX) * 4 + static_cast<int>(dir)];
            }

            int getMinCase(board::Position pos) const {
                if (pos.PosX < 0 || pos.PosX >= largeur || pos.PosY < 0 || pos.PosY >= hauteur) {
                    return INF_DIST;
                }
                const int base = ((pos.PosY * largeur) + pos.PosX) * 4;
                int m = dist[base];
                for (int d = 1; d < 4; ++d) {
                    if (dist[base + d] < m) m = dist[base + d];
                }
                return m;
            }
        };

        CarteDijkstra calculerDijkstra(const board::Plateau& plateau, board::Position cible) {
            CarteDijkstra carte;
            carte.largeur = plateau.getLargeur();
            carte.hauteur = plateau.getHauteur();
            const int nbEtats = carte.largeur * carte.hauteur * 4;
            carte.dist.assign(nbEtats, INF_DIST);

            auto encoder = [&](int x, int y, int d) {
                return ((y * carte.largeur) + x) * 4 + d;
            };

            // Construction du graphe inverse : aretes (etatArrivee -> {etatDepart, cout})
            struct Arete { int vers; int cout; };
            std::vector<std::vector<Arete>> adjInv(nbEtats);

            auto ajouterArete = [&](int u, int v, int cout) {
                adjInv[v].push_back({u, cout});
            };

            for (int y = 0; y < carte.hauteur; ++y) {
                for (int x = 0; x < carte.largeur; ++x) {
                    if (estPuits(plateau.Grille[y][x])) continue;
                    const board::Position pos{x, y};
                    const auto tapis = trouverTapis(plateau.Grille[y][x]);

                    for (int d = 0; d < 4; ++d) {
                        const auto orient = static_cast<board::Orientation>(d);
                        const int u = encoder(x, y, d);

                        // Rotations sur place
                        ajouterArete(u, encoder(x, y, (d + 1) % 4), 1);
                        ajouterArete(u, encoder(x, y, (d + 3) % 4), 1);
                        ajouterArete(u, encoder(x, y, (d + 2) % 4), 2);

                        // Avancer d'1 case
                        if (!passageBloque(plateau, pos, orient)) {
                            board::Position p = pos;
                            board::Position suiv = p.avancer(orient);
                            if (plateau.estDansLimites(suiv) && !estPuits(plateau.Grille[suiv.PosY][suiv.PosX])) {
                                ajouterArete(u, encoder(suiv.PosX, suiv.PosY, d), 1);
                            }
                        }

                        // Reculer d'1 case
                        const board::Orientation opp = orientationOpposee(orient);
                        if (!passageBloque(plateau, pos, opp)) {
                            board::Position p = pos;
                            board::Position suiv = p.avancer(opp);
                            if (plateau.estDansLimites(suiv) && !estPuits(plateau.Grille[suiv.PosY][suiv.PosX])) {
                                ajouterArete(u, encoder(suiv.PosX, suiv.PosY, d), 1);
                            }
                        }

                        // Tapis roulant : deplacement gratuit (cout 0) si non bloque et hors puits
                        if (tapis) {
                            const board::Orientation dirSortie = directionSortieTapis(*tapis);
                            if (!passageBloque(plateau, pos, dirSortie)) {
                                board::Position p = pos;
                                board::Position suiv = p.avancer(dirSortie);
                                if (plateau.estDansLimites(suiv) && !estPuits(plateau.Grille[suiv.PosY][suiv.PosX])) {
                                    int nd = d;
                                    if (const auto tapisSuiv = trouverTapis(plateau.Grille[suiv.PosY][suiv.PosX])) {
                                        int rot = 0;
                                        switch (tapisSuiv->type) {
                                            case board::TypeCase::CONV_SIMPLE_RIGHT:
                                            case board::TypeCase::CONV_DOUBLE_RIGHT:
                                                rot = +1;
                                                break;
                                            case board::TypeCase::CONV_SIMPLE_LEFT:
                                            case board::TypeCase::CONV_DOUBLE_LEFT:
                                                rot = -1;
                                                break;
                                            case board::TypeCase::CONV_SIMPLE_STRAIGHT_RIGHT:
                                            case board::TypeCase::CONV_DOUBLE_STRAIGHT_RIGHT:
                                                if (dirSortie != tapisSuiv->orientation) rot = +1;
                                                break;
                                            case board::TypeCase::CONV_SIMPLE_STRAIGHT_LEFT:
                                            case board::TypeCase::CONV_DOUBLE_STRAIGHT_LEFT:
                                                if (dirSortie != tapisSuiv->orientation) rot = -1;
                                                break;
                                            default:
                                                break;
                                        }
                                        nd = (d + rot + 4) % 4;
                                    }
                                    ajouterArete(u, encoder(suiv.PosX, suiv.PosY, nd), 0);
                                }
                            }
                        }
                    }
                }
            }

            if (!plateau.estDansLimites(cible) || estPuits(plateau.Grille[cible.PosY][cible.PosX])) {
                return carte;
            }

            using ElementFile = std::pair<int, int>; // (distance, etat)
            std::priority_queue<ElementFile, std::vector<ElementFile>, std::greater<ElementFile>> pq;
            for (int d = 0; d < 4; ++d) {
                const int s = encoder(cible.PosX, cible.PosY, d);
                carte.dist[s] = 0;
                pq.push({0, s});
            }

            while (!pq.empty()) {
                const auto [dCur, u] = pq.top();
                pq.pop();
                if (dCur > carte.dist[u]) continue;
                for (const auto& ar : adjInv[u]) {
                    const int nd = dCur + ar.cout;
                    if (nd < carte.dist[ar.vers]) {
                        carte.dist[ar.vers] = nd;
                        pq.push({nd, ar.vers});
                    }
                }
            }
            return carte;
        }

        // Cout d'orientation precis (en quarts de tour : 0, 1 ou 2) vers la cible,
        // sans penaliser le fait de finir face a un mur ou un puits.
        int coutAlignement(const board::Robot& robot, board::Position cible) {
            const board::Position pos = robot.getPosition();
            const int dx = cible.PosX - pos.PosX;
            const int dy = cible.PosY - pos.PosY;
            if (dx == 0 && dy == 0) return 0;

            bool aligneX = (dx > 0 && robot.getDirection() == board::Orientation::EST) ||
                           (dx < 0 && robot.getDirection() == board::Orientation::OUEST);
            bool aligneY = (dy > 0 && robot.getDirection() == board::Orientation::SUD) ||
                           (dy < 0 && robot.getDirection() == board::Orientation::NORD);

            if (aligneX || aligneY) return 0;
            // Si la cible est en diagonale, une seule rotation de 90 degres aligne deja un axe.
            if (dx != 0 && dy != 0) return 1;
            // Sur la meme ligne ou colonne : perpendiculaire (1) ou dos a la cible (2).
            const bool opposeX = (dx > 0 && robot.getDirection() == board::Orientation::OUEST) ||
                                 (dx < 0 && robot.getDirection() == board::Orientation::EST);
            const bool opposeY = (dy > 0 && robot.getDirection() == board::Orientation::NORD) ||
                                 (dy < 0 && robot.getDirection() == board::Orientation::SUD);
            return (opposeX || opposeY) ? 2 : 1;
        }

        struct ScoreDifficile {
            bool aToucheDrapeau = false;
            bool estDetruit = false;
            int phaseDrapeau = 6;
            int coutTotal = INF_DIST;
            int vitesseTotale = 0;
            int distanceCible = INF_DIST;
            int degatsFin = 0;
            board::Position posFin;
        };

        bool estMeilleurScoreDifficile(const ScoreDifficile& a, const ScoreDifficile& b) {
            if (a.aToucheDrapeau != b.aToucheDrapeau) return a.aToucheDrapeau;
            if (a.estDetruit != b.estDetruit) return !a.estDetruit;
            if (a.aToucheDrapeau && a.phaseDrapeau != b.phaseDrapeau) return a.phaseDrapeau < b.phaseDrapeau;
            if (a.coutTotal != b.coutTotal) return a.coutTotal < b.coutTotal;
            return a.vitesseTotale > b.vitesseTotale;
        }

        ScoreDifficile evaluerCombinaisonDifficile(const board::Plateau& plateau,
                                                   const board::Robot& robotInitial,
                                                   const players::TableauDeBord& t2b,
                                                   const std::vector<players::CarteProgramme>& mainJ,
                                                   const std::array<int, 5>& indices,
                                                   board::Position cibleDrapeau,
                                                   std::optional<board::Position> drapeauSuivant,
                                                   const CarteDijkstra& dijkstraCible,
                                                   const CarteDijkstra* dijkstraSuivant,
                                                   const std::vector<std::vector<int>>& carteLasers,
                                                   int distArchiveInitiale) {
            board::Robot robot = robotInitial;
            ScoreDifficile score;

            const int degatsInitial = t2b.getDegats();
            const int viesInitiales = t2b.getVies();
            int degatsCumules = degatsInitial;
            int meilleurDistArchive = distArchiveInitiale;

            for (int phaseIdx = 0; phaseIdx < 5 && !robot.estDetruit(); ++phaseIdx) {
                std::optional<players::CarteProgramme> carte;
                if (t2b.estVerrouille(phaseIdx)) {
                    carte = t2b.getRegistre(phaseIdx);
                } else if (indices[phaseIdx] >= 0 && indices[phaseIdx] < static_cast<int>(mainJ.size())) {
                    carte = mainJ[indices[phaseIdx]];
                    score.vitesseTotale += carte->vitesse;
                }

                // Etape B : deplacement du robot selon la carte
                if (carte.has_value()) {
                    simulerCarte(plateau, robot, carte->type);
                }
                if (robot.estDetruit()) break;

                // Etape C : activation des elements du plateau (meme ordre que GameEngine)
                const int phaseCourante = phaseIdx + 1;
                simulerTapis(plateau, robot, true);
                simulerTapis(plateau, robot, false);

                if (!robot.estDetruit() && plateau.estDansLimites(robot.getPosition())) {
                    const board::Position pos = robot.getPosition();
                    if (const auto rep = trouverRepoussoir(plateau.Grille[pos.PosY][pos.PosX], phaseCourante)) {
                        simulerPas(plateau, robot, rep->orientation);
                    }
                }
                if (!robot.estDetruit() && plateau.estDansLimites(robot.getPosition())) {
                    const board::Position pos = robot.getPosition();
                    if (const auto eng = trouverEngrenage(plateau.Grille[pos.PosY][pos.PosX])) {
                        robot.tourner(eng->type == board::TypeCase::GEAR_RIGHT ? +1 : -1);
                    }
                }
                if (robot.estDetruit()) break;

                // Etape D : lasers du plateau et limite de destruction (10 degats)
                const board::Position posApresMouv = robot.getPosition();
                if (plateau.estDansLimites(posApresMouv)) {
                    degatsCumules += carteLasers[posApresMouv.PosY][posApresMouv.PosX];
                    if (degatsCumules >= 10) {
                        robot.detruire();
                        break;
                    }
                }

                // Etape E : drapeau cible et mise a jour de l'archive (drapeau ou site de reparation)
                if (posApresMouv.PosX == cibleDrapeau.PosX && posApresMouv.PosY == cibleDrapeau.PosY) {
                    if (!score.aToucheDrapeau) {
                        score.aToucheDrapeau = true;
                        score.phaseDrapeau = phaseCourante;
                    }
                    meilleurDistArchive = 0;
                } else if (plateau.estDansLimites(posApresMouv) &&
                           estSiteReparation(plateau.Grille[posApresMouv.PosY][posApresMouv.PosX])) {
                    const int dArch = dijkstraCible.getMinCase(posApresMouv);
                    const int dArchEff = (dArch < INF_DIST) ? dArch : distanceManhattan(posApresMouv, cibleDrapeau);
                    if (dArchEff < meilleurDistArchive) {
                        meilleurDistArchive = dArchEff;
                    }
                }
            }

            score.estDetruit = robot.estDetruit();
            score.posFin = robot.getPosition();

            // Reparation de fin de tour si le robot termine vivant sur un site de reparation
            int degatsFin = std::min(10, degatsCumules);
            if (!score.estDetruit && plateau.estDansLimites(score.posFin) &&
                estSiteReparation(plateau.Grille[score.posFin.PosY][score.posFin.PosX]) &&
                degatsFin > 0) {
                degatsFin -= 1;
            }
            score.degatsFin = degatsFin;

            const int verrousInit = std::clamp(degatsInitial - 4, 0, 5);
            const int verrousFin = std::clamp(degatsFin - 4, 0, 5);
            const int nouveauxVerrous = verrousFin - verrousInit;
            const int deltaDegats = degatsFin - degatsInitial;
            const bool archiveAmelioree = (meilleurDistArchive < distArchiveInitiale);

            // Distance via Dijkstra (repli sur Manhattan si inaccessible) et cout d'alignement precis
            int dist = 0;
            int coutOrient = 0;
            if (score.aToucheDrapeau) {
                if (drapeauSuivant.has_value() && dijkstraSuivant != nullptr && !score.estDetruit) {
                    const int d = dijkstraSuivant->get(score.posFin, robot.getDirection());
                    dist = (d < INF_DIST) ? d : distanceManhattan(score.posFin, *drapeauSuivant);
                    coutOrient = coutAlignement(robot, *drapeauSuivant);
                }
                score.distanceCible = dist;
            } else {
                const int d = dijkstraCible.get(score.posFin, robot.getDirection());
                dist = (d < INF_DIST) ? d : distanceManhattan(score.posFin, cibleDrapeau);
                coutOrient = score.estDetruit ? 0 : coutAlignement(robot, cibleDrapeau);
                score.distanceCible = dist;
            }

            const int poidsDegats = (viesInitiales <= 1) ? 18 : 8;
            score.coutTotal = dist * 10
                            + deltaDegats * poidsDegats
                            + nouveauxVerrous * 12
                            + coutOrient * 3
                            - (archiveAmelioree ? 4 : 0);
            return score;
        }

        void explorerCombinaisonsDifficile(int posLibre,
                                           int nbRestantes,
                                           const std::vector<int>& registresLibres,
                                           const std::vector<int>& dispo,
                                           std::vector<bool>& utilise,
                                           std::array<int, 5>& courant,
                                           std::array<int, 5>& meilleurIndices,
                                           ScoreDifficile& meilleurScore,
                                           bool& aMeilleur,
                                           const board::Plateau& plateau,
                                           const board::Robot& robotInitial,
                                           const players::TableauDeBord& t2b,
                                           const std::vector<players::CarteProgramme>& mainJ,
                                           board::Position cibleDrapeau,
                                           std::optional<board::Position> drapeauSuivant,
                                           const CarteDijkstra& dijkstraCible,
                                           const CarteDijkstra* dijkstraSuivant,
                                           const std::vector<std::vector<int>>& carteLasers,
                                           int distArchiveInitiale) {
            if (posLibre == static_cast<int>(registresLibres.size()) || nbRestantes == 0) {
                const ScoreDifficile score = evaluerCombinaisonDifficile(
                    plateau, robotInitial, t2b, mainJ, courant,
                    cibleDrapeau, drapeauSuivant, dijkstraCible, dijkstraSuivant,
                    carteLasers, distArchiveInitiale
                );
                if (!aMeilleur || estMeilleurScoreDifficile(score, meilleurScore)) {
                    meilleurScore = score;
                    meilleurIndices = courant;
                    aMeilleur = true;
                }
                return;
            }

            const int reg = registresLibres[posLibre];
            for (std::size_t i = 0; i < dispo.size(); ++i) {
                if (utilise[i]) continue;
                utilise[i] = true;
                courant[reg] = dispo[i];
                explorerCombinaisonsDifficile(
                    posLibre + 1, nbRestantes - 1, registresLibres, dispo, utilise,
                    courant, meilleurIndices, meilleurScore, aMeilleur,
                    plateau, robotInitial, t2b, mainJ,
                    cibleDrapeau, drapeauSuivant, dijkstraCible, dijkstraSuivant,
                    carteLasers, distArchiveInitiale
                );
                utilise[i] = false;
            }
            courant[reg] = -1;
        }

        // Cache de la decision contextuelle hors-tension calculee pendant ProgrammationDifficile,
        // car JoueurIA::choisirHorsTension() ne recoit pas le Plateau en parametre.
        struct DecisionHorsTension {
            int degats = -1;
            int vies = -1;
            int posX = -1;
            int posY = -1;
            board::Orientation dir = board::Orientation::NORD;
            bool activer = false;
        };

        std::unordered_map<int, DecisionHorsTension>& cacheHorsTensionDifficile() {
            static std::unordered_map<int, DecisionHorsTension> cache;
            return cache;
        }

        bool calculerHorsTensionContextuel(const players::TableauDeBord& t2b,
                                           const ScoreDifficile& meilleurScore,
                                           const board::Plateau& plateau,
                                           const std::vector<std::vector<int>>& carteLasers) {
            const int degatsFin = meilleurScore.estDetruit ? 2 : meilleurScore.degatsFin;
            const int vies = t2b.getVies();
            if (degatsFin <= 2) return false;
            if (meilleurScore.estDetruit) return false;

            const int laserPosFin = plateau.estDansLimites(meilleurScore.posFin)
                                  ? carteLasers[meilleurScore.posFin.PosY][meilleurScore.posFin.PosX]
                                  : 0;
            // Evite de rester hors-tension sous un feu laser tres fort (>= 5 reverrouille des registres)
            if (laserPosFin >= 5) return false;
            if (laserPosFin >= 3 && degatsFin <= 5) return false;

            // Si le drapeau est tout proche et qu'on n'est pas en danger critique, on joue d'abord
            const int distFin = meilleurScore.distanceCible;
            if (distFin <= 3 && degatsFin <= 5 && vies > 1) return false;
            if (distFin <= 1 && degatsFin < 10) return false;

            // Decisions en fonction des degats et des vies restantes
            if (degatsFin >= 6) return true;
            if (vies <= 1 && degatsFin >= 4) return true;
            if (degatsFin >= 5 && distFin > 3) return true;
            if (degatsFin == 4 && distFin > 5) return true;
            return false;
        }

    } // namespace

    std::array<int, 5> ProgrammationFacile(const players::TableauDeBord& t2b, std::vector<int>& dispo) {
        // Pas de mise hors-tension
        // Selection des cartes pseudo-aleatoire
        std::array<int, 5> indices{-1, -1, -1, -1, -1};
        const int n = static_cast<int>(dispo.size());

        static std::mt19937 rng{std::random_device{}()};
        std::shuffle(dispo.begin(), dispo.end(), rng);

        int k = 0;
        for (int p = 0; p < 5; ++p) {
            if (!t2b.estVerrouille(p) && k < n) {
                indices[p] = dispo[k++];
            }
        }
        return indices;
    }

    std::array<int, 5> ProgrammationMoyen(const players::JoueurIA& joueur,
                                          const players::TableauDeBord& t2b,
                                          std::vector<int>& dispo,
                                          const board::Plateau& plateau) {
        // Mise hors-tension si le joueur a pris 4 points de degats ou plus.
        // choisirHorsTension() est const : la declaration effective dans le moteur est effectuee
        // lors de l'etat DECLARATION_HORS_TENSION (effet au debut du tour suivant), donc on
        // calcule quand meme une programmation valide pour finir le tour en cours.
        if (t2b.getDegats() >= 4) {
            (void)joueur.choisirHorsTension();
        }

        // Recherche du prochain drapeau a atteindre (id == dernierDrapeauTouche + 1)
        const int idDrapeauCible = joueur.getDernierDrapeauTouche() + 1;
        std::optional<board::Position> cibleDrapeau;
        std::optional<board::Position> drapeauSuivant;
        for (const auto& d : plateau.Drapeaux) {
            if (d.id == idDrapeauCible) {
                cibleDrapeau = d.pos;
            } else if (d.id == idDrapeauCible + 1) {
                drapeauSuivant = d.pos;
            }
        }
        if (!cibleDrapeau.has_value()) {
            return ProgrammationFacile(t2b, dispo);
        }

        std::vector<int> registresLibres;
        registresLibres.reserve(5);
        for (int p = 0; p < 5; ++p) {
            if (!t2b.estVerrouille(p)) {
                registresLibres.push_back(p);
            }
        }

        const auto mainJ = joueur.getMain();
        const board::Robot robotInitial = joueur.getRobot();

        std::array<int, 5> courant{-1, -1, -1, -1, -1};
        std::array<int, 5> meilleurIndices{-1, -1, -1, -1, -1};
        std::vector<bool> utilise(dispo.size(), false);
        ScoreSimulation meilleurScore;
        bool aMeilleur = false;

        explorerCombinaisons(
            0, static_cast<int>(dispo.size()), registresLibres, dispo, utilise,
            courant, meilleurIndices, meilleurScore, aMeilleur,
            plateau, robotInitial, t2b, mainJ, *cibleDrapeau, drapeauSuivant
        );

        return meilleurIndices;
    }
    std::array<int, 5> ProgrammationDifficile(const players::JoueurIA& joueur,
                                              const players::TableauDeBord& t2b,
                                              std::vector<int>& dispo,
                                              const board::Plateau& plateau) {
        // Recherche du drapeau cible et du suivant
        const int idDrapeauCible = joueur.getDernierDrapeauTouche() + 1;
        std::optional<board::Position> cibleDrapeau;
        std::optional<board::Position> drapeauSuivant;
        for (const auto& d : plateau.Drapeaux) {
            if (d.id == idDrapeauCible) {
                cibleDrapeau = d.pos;
            } else if (d.id == idDrapeauCible + 1) {
                drapeauSuivant = d.pos;
            }
        }
        if (!cibleDrapeau.has_value()) {
            return ProgrammationFacile(t2b, dispo);
        }

        // Precalculs uniques par tour : Dijkstra et carte des lasers du plateau
        const CarteDijkstra dijkstraCible = calculerDijkstra(plateau, *cibleDrapeau);
        std::optional<CarteDijkstra> dijkstraSuivant;
        if (drapeauSuivant.has_value()) {
            dijkstraSuivant = calculerDijkstra(plateau, *drapeauSuivant);
        }
        const auto carteLasers = calculerCarteLasers(plateau);

        const board::Robot robotInitial = joueur.getRobot();
        const board::Position archiveInit = robotInitial.getArchive();
        const int dArch = dijkstraCible.getMinCase(archiveInit);
        const int distArchiveInitiale = (dArch < INF_DIST)
                                      ? dArch
                                      : distanceManhattan(archiveInit, *cibleDrapeau);

        std::vector<int> registresLibres;
        registresLibres.reserve(5);
        for (int p = 0; p < 5; ++p) {
            if (!t2b.estVerrouille(p)) {
                registresLibres.push_back(p);
            }
        }

        const auto mainJ = joueur.getMain();
        std::array<int, 5> courant{-1, -1, -1, -1, -1};
        std::array<int, 5> meilleurIndices{-1, -1, -1, -1, -1};
        std::vector<bool> utilise(dispo.size(), false);
        ScoreDifficile meilleurScore;
        bool aMeilleur = false;

        explorerCombinaisonsDifficile(
            0, static_cast<int>(dispo.size()), registresLibres, dispo, utilise,
            courant, meilleurIndices, meilleurScore, aMeilleur,
            plateau, robotInitial, t2b, mainJ,
            *cibleDrapeau, drapeauSuivant, dijkstraCible,
            dijkstraSuivant ? &(*dijkstraSuivant) : nullptr,
            carteLasers, distArchiveInitiale
        );

        // Memorise la decision contextuelle de hors-tension pour DECLARATION_HORS_TENSION
        const bool horsTension = calculerHorsTensionContextuel(t2b, meilleurScore, plateau, carteLasers);
        cacheHorsTensionDifficile()[joueur.getId()] = {
            t2b.getDegats(),
            t2b.getVies(),
            robotInitial.getPosition().PosX,
            robotInitial.getPosition().PosY,
            robotInitial.getDirection(),
            horsTension
        };

        return meilleurIndices;
    }

    std::optional<std::pair<board::Position, board::Orientation>> choisirRespawnDifficile(
        const players::JoueurIA& joueur,
        const board::Plateau& plateau,
        const std::vector<std::pair<board::Position, std::vector<board::Orientation>>>& options) {
        if (options.empty()) return std::nullopt;

        const int idDrapeauCible = joueur.getDernierDrapeauTouche() + 1;
        std::optional<board::Position> cibleDrapeau;
        for (const auto& d : plateau.Drapeaux) {
            if (d.id == idDrapeauCible) {
                cibleDrapeau = d.pos;
                break;
            }
        }

        const auto carteLasers = calculerCarteLasers(plateau);
        std::optional<CarteDijkstra> dijkstraCible;
        if (cibleDrapeau.has_value()) {
            dijkstraCible = calculerDijkstra(plateau, *cibleDrapeau);
        }

        std::optional<std::pair<board::Position, board::Orientation>> meilleur;
        int meilleurLaser = INF_DIST;
        int meilleurDist = INF_DIST;
        int meilleurOrient = INF_DIST;

        for (const auto& [pos, dirs] : options) {
            const int laser = plateau.estDansLimites(pos) ? carteLasers[pos.PosY][pos.PosX] : 0;
            for (const auto dir : dirs) {
                int dist = 0;
                int orient = 0;
                if (cibleDrapeau.has_value() && dijkstraCible.has_value()) {
                    const int d = dijkstraCible->get(pos, dir);
                    dist = (d < INF_DIST) ? d : distanceManhattan(pos, *cibleDrapeau);
                    board::Robot rTmp(joueur.getId(), pos, dir);
                    orient = coutAlignement(rTmp, *cibleDrapeau);
                }

                const bool estMeilleur = !meilleur.has_value()
                    || (laser < meilleurLaser)
                    || (laser == meilleurLaser && dist < meilleurDist)
                    || (laser == meilleurLaser && dist == meilleurDist && orient < meilleurOrient);

                if (estMeilleur) {
                    meilleur = std::make_pair(pos, dir);
                    meilleurLaser = laser;
                    meilleurDist = dist;
                    meilleurOrient = orient;
                }
            }
        }
        return meilleur;
    }

} // namespace ia

namespace players {

    JoueurIA::JoueurIA(TableauDeBord t2b, board::Robot robot, NiveauIA niveau)
        : Joueur(std::move(t2b), robot), niveau(niveau) {}

    NiveauIA JoueurIA::getNiveau() const {
        return niveau;
    }

    std::shared_ptr<Joueur> JoueurIA::clone() const {
        return std::make_shared<JoueurIA>(*this);
    }

    bool JoueurIA::estIA() const {
        return true;
    }

    std::array<int, 5> JoueurIA::choisirProgrammation(const board::Plateau& plateau) const {
        std::array<int, 5> indices{-1, -1, -1, -1, -1};
        const auto mainJ = getMain();
        const auto t2b = getTableau();
        const int n = static_cast<int>(mainJ.size());
        if (n <= 0) return indices;

        std::vector<int> dispo(n);
        std::iota(dispo.begin(), dispo.end(), 0);

        switch (niveau) {
            case Facile:
                return ia::ProgrammationFacile(t2b, dispo);
            case Moyen:
                return ia::ProgrammationMoyen(*this, t2b, dispo, plateau);
            case Difficile:
                return ia::ProgrammationDifficile(*this, t2b, dispo, plateau);
            default:
                return indices;
        }
    }

    bool JoueurIA::choisirHorsTension() const {
        const auto t2b = getTableau();
        switch (niveau) {
            case Moyen:
                return t2b.getDegats() >= 4;
            case Difficile: {
                const auto& cache = ia::cacheHorsTensionDifficile();
                const auto it = cache.find(getId());
                const auto r = getRobot();
                if (it != cache.end() &&
                    it->second.degats == t2b.getDegats() &&
                    it->second.vies == t2b.getVies() &&
                    it->second.posX == r.getPosition().PosX &&
                    it->second.posY == r.getPosition().PosY &&
                    it->second.dir == r.getDirection()) {
                    return it->second.activer;
                }
                return (t2b.getVies() <= 1 && t2b.getDegats() >= 4) || (t2b.getDegats() >= 5);
            }
            default:
                return false;
        }
    }

    bool JoueurIA::choisirMaintienHorsTension() const {
        return false;
    }

} // namespace players