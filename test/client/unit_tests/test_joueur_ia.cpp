#include <boost/test/unit_test.hpp>

#include "../../../src/shared/players/JoueurIA.h"
#include "../../../src/shared/players/Joueur.h"
#include "../../../src/shared/players/NiveauIA.h"
#include "../../../src/shared/players/TableauDeBord.h"
#include "../../../src/shared/players/CarteProgramme.h"
#include "../../../src/shared/players/TypeMouvement.h"
#include "../../../src/shared/board/Plateau.h"
#include "../../../src/shared/board/Robot.h"
#include "../../../src/shared/board/Position.h"
#include "../../../src/shared/board/Orientation.h"
#include "../../../src/shared/board/TypeCase.h"
#include "../../../src/shared/board/Drapeau.h"
#include "../../../src/server/engines/GameEngine.h"

#include <array>
#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <vector>

namespace ia {
    std::optional<std::pair<board::Position, board::Orientation>> choisirRespawnDifficile(
        const players::JoueurIA& joueur,
        const board::Plateau& plateau,
        const std::vector<std::pair<board::Position, std::vector<board::Orientation>>>& options
    );
}

namespace {

std::vector<players::CarteProgramme> makeMainStandard(int n) {
    std::vector<players::CarteProgramme> m;
    for (int i = 0; i < n; ++i) {
        m.push_back({
            i + 1,
            static_cast<players::TypeMouvement>(i % 7),
            100 + i * 50,
            true
        });
    }
    return m;
}

void verifierProgrammationValide(const std::array<int, 5>& prog,
                                 const players::TableauDeBord& t2b,
                                 std::size_t tailleMain) {
    std::set<int> vus;
    std::size_t nbLibres = 0;
    for (int p = 0; p < 5; ++p) {
        if (t2b.estVerrouille(p)) {
            BOOST_CHECK_EQUAL(prog[p], -1);
        } else {
            ++nbLibres;
            if (prog[p] != -1) {
                BOOST_CHECK_GE(prog[p], 0);
                BOOST_CHECK_LT(static_cast<std::size_t>(prog[p]), tailleMain);
                BOOST_CHECK(vus.insert(prog[p]).second);
            }
        }
    }
    const std::size_t attendu = std::min(nbLibres, tailleMain);
    BOOST_CHECK_EQUAL(vus.size(), attendu);
}

board::Position simulerPositionSimple(const board::Plateau& plateau,
                                      board::Robot r,
                                      const std::vector<players::CarteProgramme>& mainJ,
                                      const std::array<int, 5>& prog) {
    for (int p = 0; p < 5 && !r.estDetruit(); ++p) {
        if (prog[p] < 0) continue;
        const auto type = mainJ[prog[p]].type;
        switch (type) {
            case players::TypeMouvement::TOURNER_A_DROITE: r.tourner(+1); break;
            case players::TypeMouvement::TOURNER_A_GAUCHE: r.tourner(-1); break;
            case players::TypeMouvement::DEMI_TOUR: r.tourner(+2); break;
            case players::TypeMouvement::RECULER_1_CASE: {
                auto opp = static_cast<board::Orientation>((static_cast<int>(r.getDirection()) + 2) % 4);
                if (!plateau.passageBloque(r.getPosition(), opp)) {
                    r.setPosition(r.getPosition().avancer(opp));
                }
                break;
            }
            case players::TypeMouvement::AVANCER_1_CASE:
            case players::TypeMouvement::AVANCER_2_CASES:
            case players::TypeMouvement::AVANCER_3_CASES: {
                int steps = (type == players::TypeMouvement::AVANCER_1_CASE) ? 1
                          : (type == players::TypeMouvement::AVANCER_2_CASES ? 2 : 3);
                for (int s = 0; s < steps && !r.estDetruit(); ++s) {
                    if (plateau.passageBloque(r.getPosition(), r.getDirection())) break;
                    auto next = r.getPosition().avancer(r.getDirection());
                    r.setPosition(next);
                    if (!plateau.estDansLimites(next) || plateau.getCase(next).estPuits()) {
                        r.detruire();
                    }
                }
                break;
            }
        }
    }
    return r.getPosition();
}

} // namespace

BOOST_AUTO_TEST_SUITE(JoueurIAUnitSuite)

BOOST_AUTO_TEST_CASE(ConstructeurGettersCloneEtPolymorphisme) {
    for (auto niv : {players::NiveauIA::Facile, players::NiveauIA::Moyen, players::NiveauIA::Difficile}) {
        players::JoueurIA ia(players::TableauDeBord(3), board::Robot(5, {2, 3}, board::Orientation::EST), niv);
        ia.setName("Bot");
        ia.setMain(makeMainStandard(6));

        BOOST_CHECK(ia.estIA());
        BOOST_CHECK_EQUAL(ia.getNiveau(), niv);
        BOOST_CHECK_EQUAL(ia.getId(), 5);
        BOOST_CHECK_EQUAL(ia.getName(), "Bot");
        BOOST_CHECK(!ia.choisirMaintienHorsTension());

        // Clone polymorphique et independant
        std::shared_ptr<players::Joueur> basePtr = ia.clone();
        BOOST_REQUIRE(basePtr != nullptr);
        BOOST_CHECK(basePtr->estIA());
        auto* iaClone = dynamic_cast<players::JoueurIA*>(basePtr.get());
        BOOST_REQUIRE(iaClone != nullptr);
        BOOST_CHECK_EQUAL(iaClone->getNiveau(), niv);
        BOOST_CHECK_EQUAL(iaClone->getMain().size(), 6u);

        iaClone->setName("BotCopie");
        iaClone->setMain({});
        BOOST_CHECK_EQUAL(ia.getName(), "Bot");
        BOOST_CHECK_EQUAL(ia.getMain().size(), 6u);
    }
}

BOOST_AUTO_TEST_CASE(CasLimitesMainVideEtNiveauInvalide) {
    board::Plateau plateau;
    plateau.Drapeaux = {{1, {5, 5}}};

    for (auto niv : {players::NiveauIA::Facile, players::NiveauIA::Moyen, players::NiveauIA::Difficile}) {
        players::JoueurIA ia(players::TableauDeBord(3), board::Robot(1, {0, 0}, board::Orientation::NORD), niv);
        auto prog = ia.choisirProgrammation(plateau);
        for (int v : prog) BOOST_CHECK_EQUAL(v, -1);
    }

    players::JoueurIA iaInv(
        players::TableauDeBord(3),
        board::Robot(2, {0, 0}, board::Orientation::NORD),
        static_cast<players::NiveauIA>(99)
    );
    iaInv.setMain(makeMainStandard(5));
    auto progInv = iaInv.choisirProgrammation(plateau);
    for (int v : progInv) BOOST_CHECK_EQUAL(v, -1);
    BOOST_CHECK(!iaInv.choisirHorsTension());
}

BOOST_AUTO_TEST_CASE(FacileProgrammationVerrousEtHorsTension) {
    board::Plateau plateau;
    players::JoueurIA ia(players::TableauDeBord(1), board::Robot(10, {1, 1}, board::Orientation::NORD), players::NiveauIA::Facile);

    // Hors tension toujours false quel que soit le nombre de degats ou vies
    for (int d : {0, 3, 4, 5, 6, 9}) {
        auto t = ia.getTableau();
        t.setDegats(d);
        ia.setTableau(t);
        BOOST_CHECK(!ia.choisirHorsTension());
    }

    // Main de 9 cartes, 0 verrou -> toujours 5 indices distincts valides
    auto t0 = ia.getTableau();
    t0.setDegats(0);
    ia.setTableau(t0);
    ia.setMain(makeMainStandard(9));
    std::set<std::array<int, 5>> distinctes;
    for (int essai = 0; essai < 30; ++essai) {
        auto prog = ia.choisirProgrammation(plateau);
        verifierProgrammationValide(prog, t0, 9);
        distinctes.insert(prog);
    }
    BOOST_CHECK_GT(distinctes.size(), 1u); // verifies que le melange varie

    // 6 degats (registres 3 et 4 verrouilles)
    auto t6 = ia.getTableau();
    t6.setDegats(6);
    ia.setTableau(t6);
    ia.setMain(makeMainStandard(3));
    auto prog6 = ia.choisirProgrammation(plateau);
    verifierProgrammationValide(prog6, t6, 3);

    // Main courte (2 cartes, 5 libres)
    ia.setTableau(t0);
    ia.setMain(makeMainStandard(2));
    auto prog2 = ia.choisirProgrammation(plateau);
    verifierProgrammationValide(prog2, t0, 2);

    // Tous verrouilles (9 degats)
    auto t9 = ia.getTableau();
    t9.setDegats(9);
    ia.setTableau(t9);
    ia.setMain(makeMainStandard(5));
    auto prog9 = ia.choisirProgrammation(plateau);
    verifierProgrammationValide(prog9, t9, 5);
}

BOOST_AUTO_TEST_CASE(MoyenDrapeauDirectEvitementPuitsEtHorsTension) {
    // 1. Repli sur Facile si aucun drapeau cible
    {
        board::Plateau plateauVide;
        players::JoueurIA ia(players::TableauDeBord(3), board::Robot(20, {2, 2}, board::Orientation::EST), players::NiveauIA::Moyen);
        ia.setMain(makeMainStandard(6));
        auto prog = ia.choisirProgrammation(plateauVide);
        verifierProgrammationValide(prog, ia.getTableau(), 6);
    }

    // 2. Atteint le drapeau 1 en ligne droite (2,5 -> EST -> 5,5)
    {
        board::Plateau plateau;
        plateau.Drapeaux = {{1, {5, 5}}};
        players::JoueurIA ia(players::TableauDeBord(3), board::Robot(21, {2, 5}, board::Orientation::EST), players::NiveauIA::Moyen);
        std::vector<players::CarteProgramme> mainJ = {
            {1, players::TypeMouvement::DEMI_TOUR, 10, true},
            {2, players::TypeMouvement::TOURNER_A_GAUCHE, 100, true},
            {3, players::TypeMouvement::AVANCER_3_CASES, 800, true},
            {4, players::TypeMouvement::TOURNER_A_DROITE, 120, true},
            {5, players::TypeMouvement::RECULER_1_CASE, 430, true}
        };
        ia.setMain(mainJ);
        auto prog = ia.choisirProgrammation(plateau);
        verifierProgrammationValide(prog, ia.getTableau(), mainJ.size());
        // Phase 1 doit etre AVANCER_3_CASES (indice 2) pour toucher le drapeau des la phase 1
        BOOST_CHECK_EQUAL(prog[0], 2);
    }

    // 3. Evite un puits directement devant lui
    {
        board::Plateau plateau;
        plateau.Drapeaux = {{1, {7, 5}}};
        plateau.Grille[5][3].ajouterElement(board::TypeCase::WELL, board::Orientation::NORD);
        players::JoueurIA ia(players::TableauDeBord(3), board::Robot(22, {2, 5}, board::Orientation::EST), players::NiveauIA::Moyen);
        std::vector<players::CarteProgramme> mainJ = {
            {1, players::TypeMouvement::AVANCER_1_CASE, 500, true},
            {2, players::TypeMouvement::AVANCER_2_CASES, 670, true},
            {3, players::TypeMouvement::TOURNER_A_GAUCHE, 100, true},
            {4, players::TypeMouvement::TOURNER_A_DROITE, 120, true},
            {5, players::TypeMouvement::AVANCER_1_CASE, 510, true}
        };
        ia.setMain(mainJ);
        auto prog = ia.choisirProgrammation(plateau);
        verifierProgrammationValide(prog, ia.getTableau(), mainJ.size());
        // La premiere carte ne doit pas precipiter le robot dans le puits (3,5)
        BOOST_CHECK(mainJ[prog[0]].type != players::TypeMouvement::AVANCER_1_CASE);
        BOOST_CHECK(mainJ[prog[0]].type != players::TypeMouvement::AVANCER_2_CASES);
    }

    // 4. Simulation des tapis roulants pour atteindre le drapeau + choix hors tension (seuil 4)
    {
        board::Plateau plateau;
        plateau.Drapeaux = {{1, {4, 5}}, {2, {4, 2}}};
        plateau.Grille[5][3].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::EST);
        players::JoueurIA ia(players::TableauDeBord(3), board::Robot(23, {2, 5}, board::Orientation::EST), players::NiveauIA::Moyen);
        std::vector<players::CarteProgramme> mainJ = {
            {1, players::TypeMouvement::AVANCER_1_CASE, 500, true}, // (3,5) -> tapis -> (4,5) drapeau 1 !
            {2, players::TypeMouvement::TOURNER_A_GAUCHE, 100, true},
            {3, players::TypeMouvement::AVANCER_2_CASES, 670, true},
            {4, players::TypeMouvement::DEMI_TOUR, 10, true},
            {5, players::TypeMouvement::RECULER_1_CASE, 430, true}
        };
        ia.setMain(mainJ);
        auto prog = ia.choisirProgrammation(plateau);
        verifierProgrammationValide(prog, ia.getTableau(), mainJ.size());
        BOOST_CHECK_EQUAL(prog[0], 0); // avance en (3,5) puis pousse par tapis en (4,5)

        // Test seuil hors-tension Moyen (degats >= 4)
        for (int d : {0, 1, 2, 3}) {
            auto t = ia.getTableau();
            t.setDegats(d);
            ia.setTableau(t);
            BOOST_CHECK(!ia.choisirHorsTension());
        }
        for (int d : {4, 5, 6, 9}) {
            auto t = ia.getTableau();
            t.setDegats(d);
            ia.setTableau(t);
            BOOST_CHECK(ia.choisirHorsTension());
        }
    }
}

BOOST_AUTO_TEST_CASE(DifficileDijkstraEvitementLasersEtReparation) {
    // 1. Repli sur Facile si aucun drapeau cible
    {
        board::Plateau plateauVide;
        players::JoueurIA ia(players::TableauDeBord(3), board::Robot(30, {2, 2}, board::Orientation::EST), players::NiveauIA::Difficile);
        ia.setMain(makeMainStandard(5));
        auto prog = ia.choisirProgrammation(plateauVide);
        verifierProgrammationValide(prog, ia.getTableau(), 5);
    }

    // 2. Evite une case balayee par un LASER_TRIPLE (3 degats/phase) alors qu'un chemin sur existe
    {
        board::Plateau plateau;
        plateau.Drapeaux = {{1, {10, 5}}};
        // Laser triple en (5,0) oriente NORD -> tire SUD sur toute la colonne 5 (dont (5,5))
        // Mais aussi un autre chemin vers SUD (y=6) ? Pour que les deux prennent le meme laser,
        // limitons le laser a y=5 grace a un mur au SUD de (5,5)
        plateau.Grille[0][5].ajouterElement(board::TypeCase::LASER_TRIPLE, board::Orientation::NORD);
        plateau.Grille[5][5].ajouterElement(board::TypeCase::MUR, board::Orientation::SUD);

        players::JoueurIA ia(players::TableauDeBord(3), board::Robot(31, {5, 6}, board::Orientation::EST), players::NiveauIA::Difficile);
        // Sans laser, finir sur (5,5) est plus proche (10,5), mais finir sur (5,5) inflige 3 degats
        // Verifions qu'il choisit de ne PAS rester sur la colonne laser (5,5)
        std::vector<players::CarteProgramme> mainJ = {
            {1, players::TypeMouvement::TOURNER_A_GAUCHE, 100, true}, // vers NORD (risque mur)
            {2, players::TypeMouvement::AVANCER_1_CASE, 500, true},
            {3, players::TypeMouvement::AVANCER_2_CASES, 670, true},
            {4, players::TypeMouvement::TOURNER_A_DROITE, 120, true},
            {5, players::TypeMouvement::DEMI_TOUR, 10, true}
        };
        ia.setMain(mainJ);
        auto prog = ia.choisirProgrammation(plateau);
        verifierProgrammationValide(prog, ia.getTableau(), mainJ.size());
        auto posFin = simulerPositionSimple(plateau, ia.getRobot(), mainJ, prog);
        BOOST_CHECK_GT(posFin.PosX, 5); // quitte la colonne 5 exposee au laser triple
    }

    // 3. Evite un laser mortel (degatsInitial=8 + LASER_TRIPLE=3 >= 10 -> mort)
    {
        board::Plateau plateau;
        plateau.Drapeaux = {{1, {8, 5}}};
        plateau.Grille[0][4].ajouterElement(board::TypeCase::LASER_TRIPLE, board::Orientation::NORD);

        players::TableauDeBord t(1);
        t.setDegats(8); // 1 seule carte distribuee
        players::JoueurIA ia(t, board::Robot(32, {3, 5}, board::Orientation::EST), players::NiveauIA::Difficile);
        std::vector<players::CarteProgramme> mainJ = {
            {1, players::TypeMouvement::AVANCER_1_CASE, 500, true} // irait en (4,5) et mourrait !
        };
        ia.setMain(mainJ);
        auto prog = ia.choisirProgrammation(plateau);
        verifierProgrammationValide(prog, ia.getTableau(), mainJ.size());
    }

    // 4. Profite d'un site de reparation a egalite de distance du drapeau
    {
        board::Plateau plateau;
        plateau.Drapeaux = {{1, {10, 5}}};
        // (4,4) est un site de reparation, (4,6) ne l'est pas : les deux sont a meme distance de (10,5)
        plateau.Grille[4][4].ajouterElement(board::TypeCase::REPAIR_SITE_SIMPLE, board::Orientation::NORD);

        players::TableauDeBord t(3);
        t.setDegats(3);
        players::JoueurIA ia(t, board::Robot(33, {4, 5}, board::Orientation::NORD), players::NiveauIA::Difficile);
        std::vector<players::CarteProgramme> mainJ = {
            {1, players::TypeMouvement::AVANCER_1_CASE, 500, true}, // (4,4) reparation
            {2, players::TypeMouvement::RECULER_1_CASE, 430, true}  // (4,6) normal
        };
        // 8 degats (4 verrous sur 1..4) -> 1 seul registre libre (phase 0)
        // Entre (4,4) site de reparation et (4,6) normal (meme distance a (10,5)), choisit (4,4)
        t.setDegats(8);
        t.poserCarte(1, {10, players::TypeMouvement::DEMI_TOUR, 10, false});
        t.poserCarte(2, {11, players::TypeMouvement::DEMI_TOUR, 20, false});
        t.poserCarte(3, {12, players::TypeMouvement::DEMI_TOUR, 30, false});
        t.poserCarte(4, {13, players::TypeMouvement::DEMI_TOUR, 40, false});
        ia.setTableau(t);
        ia.setMain(mainJ);
        auto prog = ia.choisirProgrammation(plateau);
        verifierProgrammationValide(prog, ia.getTableau(), mainJ.size());
        BOOST_CHECK_EQUAL(prog[0], 0); // AVANCER_1_CASE -> (4,4) site de reparation
    }

    // 5. Dijkstra contourne un mur bloquant l'acces direct au drapeau
    {
        board::Plateau plateau;
        plateau.Drapeaux = {{1, {6, 5}}};
        // Mur vertical sur (5,5) cote EST (entre (5,5) et (6,5))
        plateau.Grille[5][5].ajouterElement(board::TypeCase::MUR, board::Orientation::EST);

        players::JoueurIA ia(players::TableauDeBord(3), board::Robot(34, {5, 5}, board::Orientation::NORD), players::NiveauIA::Difficile);
        std::vector<players::CarteProgramme> mainJ = {
            {1, players::TypeMouvement::AVANCER_1_CASE, 500, true},
            {2, players::TypeMouvement::TOURNER_A_DROITE, 120, true},
            {3, players::TypeMouvement::AVANCER_1_CASE, 510, true},
            {4, players::TypeMouvement::TOURNER_A_DROITE, 140, true},
            {5, players::TypeMouvement::AVANCER_1_CASE, 520, true}
        };
        ia.setMain(mainJ);
        auto prog = ia.choisirProgrammation(plateau);
        verifierProgrammationValide(prog, ia.getTableau(), mainJ.size());
        // Contournement NORD -> EST -> SUD -> atteint (6,5) !
        auto posFin = simulerPositionSimple(plateau, ia.getRobot(), mainJ, prog);
        BOOST_CHECK_EQUAL(posFin.PosX, 6);
        BOOST_CHECK_EQUAL(posFin.PosY, 5);
    }
}

BOOST_AUTO_TEST_CASE(DifficileHorsTensionContextuelEtFallback) {
    // 1. Sans cache (avant tout appel a choisirProgrammation)
    {
        players::TableauDeBord t(3);
        t.setDegats(4);
        players::JoueurIA ia(t, board::Robot(40, {0, 0}, board::Orientation::NORD), players::NiveauIA::Difficile);
        BOOST_CHECK(!ia.choisirHorsTension()); // vies=3, degats=4 -> false

        t.setDegats(5);
        ia.setTableau(t);
        BOOST_CHECK(ia.choisirHorsTension()); // degats=5 -> true

        players::TableauDeBord tCrit(1);
        tCrit.setDegats(4);
        ia.setTableau(tCrit);
        BOOST_CHECK(ia.choisirHorsTension()); // vies=1, degats=4 -> true

        tCrit.setDegats(3);
        ia.setTableau(tCrit);
        BOOST_CHECK(!ia.choisirHorsTension()); // vies=1, degats=3 -> false
    }

    // 2. Avec cache calcule par choisirProgrammation : drapeau tout proche (dist <= 1) -> joue d'abord
    {
        board::Plateau plateau;
        plateau.Drapeaux = {{1, {5, 5}}};
        players::TableauDeBord t(3);
        t.setDegats(5); // serait true en fallback, mais drapeau tres proche -> false
        players::JoueurIA ia(t, board::Robot(41, {4, 5}, board::Orientation::EST), players::NiveauIA::Difficile);
        ia.setMain({{1, players::TypeMouvement::TOURNER_A_GAUCHE, 100, true},
                    {2, players::TypeMouvement::TOURNER_A_DROITE, 120, true},
                    {3, players::TypeMouvement::DEMI_TOUR, 10, true},
                    {4, players::TypeMouvement::RECULER_1_CASE, 430, true}});
        (void)ia.choisirProgrammation(plateau);
        BOOST_CHECK(!ia.choisirHorsTension());
    }

    // 3. Avec cache : degats >= 6 loin du drapeau et sans gros laser -> true
    {
        board::Plateau plateau;
        plateau.Drapeaux = {{1, {11, 11}}};
        players::TableauDeBord t(3);
        t.setDegats(6);
        players::JoueurIA ia(t, board::Robot(42, {0, 0}, board::Orientation::NORD), players::NiveauIA::Difficile);
        ia.setMain({{1, players::TypeMouvement::TOURNER_A_GAUCHE, 100, true},
                    {2, players::TypeMouvement::TOURNER_A_DROITE, 120, true},
                    {3, players::TypeMouvement::DEMI_TOUR, 10, true}});
        (void)ia.choisirProgrammation(plateau);
        BOOST_CHECK(ia.choisirHorsTension());
    }

    // 4. Avec cache : sous feu laser >= 5 -> false (evite de se faire reverrouiller hors tension)
    {
        board::Plateau plateau;
        plateau.Drapeaux = {{1, {11, 11}}};
        // Laser triple + laser double convergent sur (0,0)
        plateau.Grille[0][0].ajouterElement(board::TypeCase::LASER_TRIPLE, board::Orientation::NORD);
        plateau.Grille[0][2].ajouterElement(board::TypeCase::LASER_DOUBLE, board::Orientation::EST);
        players::TableauDeBord t(3);
        t.setDegats(6);
        players::JoueurIA ia(t, board::Robot(43, {0, 0}, board::Orientation::NORD), players::NiveauIA::Difficile);
        ia.setMain({{1, players::TypeMouvement::TOURNER_A_GAUCHE, 100, true},
                    {2, players::TypeMouvement::TOURNER_A_DROITE, 120, true},
                    {3, players::TypeMouvement::DEMI_TOUR, 10, true}});
        (void)ia.choisirProgrammation(plateau);
        BOOST_CHECK(!ia.choisirHorsTension());
    }
}

BOOST_AUTO_TEST_CASE(DifficileChoisirRespawn) {
    board::Plateau plateau;
    plateau.Drapeaux = {{1, {9, 5}}};
    // Case (5,5) exposee au laser triple, (5,6) sure mais moins bien orientee que EST
    plateau.Grille[0][5].ajouterElement(board::TypeCase::LASER_TRIPLE, board::Orientation::NORD);

    players::JoueurIA ia(players::TableauDeBord(2), board::Robot(50, {5, 5}, board::Orientation::NORD), players::NiveauIA::Difficile);

    // Options vides -> nullopt
    BOOST_CHECK(!ia::choisirRespawnDifficile(ia, plateau, {}).has_value());

    // Prefere (4,5) hors colonne laser (meme plus loin de (9,5)) a (5,5) sous laser triple,
    // et choisit l'orientation EST face au drapeau (9,5)
    std::vector<std::pair<board::Position, std::vector<board::Orientation>>> options = {
        {{5, 5}, {board::Orientation::EST, board::Orientation::OUEST}},
        {{4, 5}, {board::Orientation::OUEST, board::Orientation::NORD, board::Orientation::EST}}
    };
    auto choix = ia::choisirRespawnDifficile(ia, plateau, options);
    BOOST_REQUIRE(choix.has_value());
    BOOST_CHECK_EQUAL(choix->first.PosX, 4);
    BOOST_CHECK_EQUAL(choix->first.PosY, 5);
    BOOST_CHECK_EQUAL(choix->second, board::Orientation::EST);
}

BOOST_AUTO_TEST_CASE(IntegrationPartieAvecTroisNiveauxIASurMaelstrom) {
    board::Plateau plateau;
    plateau.loadPlateau(
        "assets/boards/Maelstrom.json",
        board::Orientation::NORD,
        "assets/boards/Docking_Bay_1.json"
    );

    auto j1 = std::make_shared<players::JoueurIA>(players::TableauDeBord(3), board::Robot(1, {0, 0}, board::Orientation::NORD), players::NiveauIA::Facile);
    auto j2 = std::make_shared<players::JoueurIA>(players::TableauDeBord(3), board::Robot(2, {0, 0}, board::Orientation::NORD), players::NiveauIA::Moyen);
    auto j3 = std::make_shared<players::JoueurIA>(players::TableauDeBord(3), board::Robot(3, {0, 0}, board::Orientation::NORD), players::NiveauIA::Difficile);
    j1->setQuaiDepart(1);
    j2->setQuaiDepart(2);
    j3->setQuaiDepart(3);

    engines::GameEngine engine(plateau, {j1, j2, j3});
    engine.demarrerNouveauTour();

    for (int tour = 0; tour < 2 && engine.getGameState().etatTour != state::EtatTour::PARTIE_TERMINEE; ++tour) {
        int garde = 0;
        while (engine.getGameState().etatTour != state::EtatTour::PARTIE_TERMINEE && garde++ < 60) {
            const auto etat = engine.getGameState().etatTour;
            if (engine.estEnAttenteActionJoueur()) {
                for (const auto& j : engine.getGameState().joueurs) {
                    if (etat == state::EtatTour::MAINTIEN_HORS_TENSION && !j->aReponduMaintienHorsTension) {
                        BOOST_CHECK(engine.repondreMaintienHorsTension(j->getId(), j->choisirMaintienHorsTension()));
                    } else if (etat == state::EtatTour::PROGRAMMATION && j->peutProgrammer() && !j->aValideProgrammation) {
                        auto prog = j->choisirProgrammation(engine.getGameState().plateau);
                        verifierProgrammationValide(prog, j->getTableau(), j->getMain().size());
                        BOOST_CHECK(engine.soumettreProgrammation(j->getId(), prog));
                    } else if (etat == state::EtatTour::DECLARATION_HORS_TENSION && j->peutProgrammer() && !j->aDeclareHorsTension) {
                        BOOST_CHECK(engine.declarerHorsTension(j->getId(), j->choisirHorsTension()));
                    } else if (etat == state::EtatTour::PREPARATION_FIN_TOUR && j->enAttenteRespawn) {
                        auto posVal = engine.getPositionsRespawnValides(j->getId());
                        auto dirVal = engine.getDirectionsRespawnValides(j->getId(), posVal[0]);
                        BOOST_CHECK(engine.choisirRespawn(j->getId(), posVal[0], dirVal[0], false));
                    }
                }
            }
            engine.executerEtapeSuivante();
            if (etat == state::EtatTour::PREPARATION_FIN_TOUR) break;
        }
    }

    BOOST_CHECK_GE(engine.getGameState().numeroTour, 2);
}

BOOST_AUTO_TEST_SUITE_END()
