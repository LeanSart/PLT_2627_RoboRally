#include <boost/test/unit_test.hpp>

#include "../../../src/client/engines/CombatEtDegats.h"
#include "../../../src/client/engines/ContexteMoteur.h"
#include "../../../src/client/engines/EvenementJeu.h"
#include "../../../src/client/engines/TypeEvenement.h"
#include "../../../src/client/state/GameState.h"
#include "../../../src/client/state/EtatTour.h"
#include "../../../src/client/state/EtatPhase.h"
#include "../../../src/client/players/Joueur.h"
#include "../../../src/client/players/TableauDeBord.h"
#include "../../../src/client/players/PaquetCartes.h"
#include "../../../src/client/players/CarteProgramme.h"
#include "../../../src/client/players/TypeMouvement.h"
#include "../../../src/client/board/Plateau.h"
#include "../../../src/client/board/Robot.h"
#include "../../../src/client/board/Position.h"
#include "../../../src/client/board/Orientation.h"
#include "../../../src/client/board/TypeCase.h"

#include <memory>
#include <string>
#include <vector>

namespace {

std::shared_ptr<players::Joueur> makeJoueur(
    int id,
    board::Position pos,
    board::Orientation dir,
    int vies = 3
) {
    auto j = std::make_shared<players::Joueur>(
        players::TableauDeBord(vies),
        board::Robot(id, pos, dir)
    );
    j->setId(id);
    j->setQuaiDepart(id);
    j->setName("J" + std::to_string(id));
    return j;
}

state::GameState makeState() {
    state::GameState gs;
    gs.etatTour = state::EtatTour::EXECUTION_PHASES;
    gs.etatPhase = state::EtatPhase::ETAPE_D_TIRS_LASERS;
    gs.numeroTour = 1;
    gs.phaseCourante = 1;
    gs.idGagnant = -1;
    return gs;
}

int compterEvenements(const std::vector<engines::EvenementJeu>& evs, engines::TypeEvenement type) {
    int count = 0;
    for (const auto& e : evs) {
        if (e.type == type) ++count;
    }
    return count;
}

bool contientPos(const std::vector<board::Position>& list, int x, int y) {
    for (const auto& p : list) {
        if (p.PosX == x && p.PosY == y) return true;
    }
    return false;
}

bool contientDir(const std::vector<board::Orientation>& list, board::Orientation d) {
    for (auto o : list) {
        if (o == d) return true;
    }
    return false;
}

} // namespace

BOOST_AUTO_TEST_SUITE(CombatEtDegatsUnitSuite)

BOOST_AUTO_TEST_CASE(AppliquerDegatsCasLimitesVerrousEtDestruction) {
    state::GameState gs = makeState();
    players::PaquetCartes<players::CarteProgramme> paquet;
    std::vector<engines::EvenementJeu> evs;
    engines::ContexteMoteur ctx{gs, paquet, evs};

    auto j1 = makeJoueur(1, {3, 3}, board::Orientation::NORD, 2);
    auto t1 = j1->getTableau();
    for (int i = 0; i < 5; ++i) {
        t1.poserCarte(i, {10 + i, players::TypeMouvement::AVANCER_1_CASE, 500, true});
    }
    j1->setTableau(t1);

    auto jDetruit = makeJoueur(2, {5, 5}, board::Orientation::NORD, 2);
    auto rDet = jDetruit->getRobot();
    rDet.detruire();
    jDetruit->setRobot(rDet);

    auto jElim = makeJoueur(3, {7, 7}, board::Orientation::NORD, 0);
    gs.joueurs = {j1, jDetruit, jElim};

    // nbDegats <= 0, robot detruit, joueur elimine : sans effet
    engines::CombatEtDegats::appliquerDegats(ctx, *j1, 0);
    engines::CombatEtDegats::appliquerDegats(ctx, *j1, -3);
    engines::CombatEtDegats::appliquerDegats(ctx, *jDetruit, 4);
    engines::CombatEtDegats::appliquerDegats(ctx, *jElim, 4);
    BOOST_CHECK(evs.empty());
    BOOST_CHECK_EQUAL(j1->getTableau().getDegats(), 0);
    BOOST_CHECK_EQUAL(jDetruit->getTableau().getDegats(), 0);
    BOOST_CHECK_EQUAL(jElim->getTableau().getDegats(), 0);

    // 4 degats : aucun verrou
    engines::CombatEtDegats::appliquerDegats(ctx, *j1, 4);
    BOOST_CHECK_EQUAL(j1->getTableau().getDegats(), 4);
    BOOST_CHECK(!j1->getRobot().estDetruit());
    BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::DEGAT_RECU), 1);
    BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::REGISTRE_VERROUILLE), 0);
    BOOST_CHECK_EQUAL(evs[0].valeur, 4);

    // +3 degats -> 7 degats : verrouille registres 4, 3, 2 (evenements 1-indexes: 5, 4, 3)
    evs.clear();
    engines::CombatEtDegats::appliquerDegats(ctx, *j1, 3);
    BOOST_CHECK_EQUAL(j1->getTableau().getDegats(), 7);
    BOOST_CHECK(!j1->getRobot().estDetruit());
    BOOST_CHECK(j1->getTableau().estVerrouille(4));
    BOOST_CHECK(j1->getTableau().estVerrouille(3));
    BOOST_CHECK(j1->getTableau().estVerrouille(2));
    BOOST_CHECK(!j1->getTableau().estVerrouille(1));
    BOOST_CHECK(j1->getTableau().estRevele(4));
    BOOST_CHECK(j1->getTableau().estRevele(3));
    BOOST_CHECK(j1->getTableau().estRevele(2));
    BOOST_REQUIRE_EQUAL(evs.size(), 4u);
    BOOST_CHECK_EQUAL(evs[0].type, engines::TypeEvenement::DEGAT_RECU);
    BOOST_CHECK_EQUAL(evs[1].type, engines::TypeEvenement::REGISTRE_VERROUILLE);
    BOOST_CHECK_EQUAL(evs[1].valeur, 5);
    BOOST_CHECK_EQUAL(evs[2].valeur, 4);
    BOOST_CHECK_EQUAL(evs[3].valeur, 3);

    // +5 degats -> plafonne a 10 -> destruction automatique du robot
    evs.clear();
    engines::CombatEtDegats::appliquerDegats(ctx, *j1, 5);
    BOOST_CHECK_EQUAL(j1->getTableau().getDegats(), 10);
    BOOST_CHECK(j1->getRobot().estDetruit());
    BOOST_CHECK_EQUAL(j1->getTableau().getVies(), 1);
    BOOST_REQUIRE_EQUAL(gs.ordreDestructionTour.size(), 1u);
    BOOST_CHECK_EQUAL(gs.ordreDestructionTour[0], 1);
    BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::REGISTRE_VERROUILLE), 2);
    BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::ROBOT_DETRUIT), 1);
}

BOOST_AUTO_TEST_CASE(AppliquerDegatsEnHorsTensionPoseCarteVerrouillee) {
    state::GameState gs = makeState();
    players::PaquetCartes<players::CarteProgramme> paquet;
    paquet.setCartes(
        {
            {101, players::TypeMouvement::AVANCER_1_CASE, 500, true},
            {102, players::TypeMouvement::TOURNER_A_DROITE, 200, true},
            {103, players::TypeMouvement::DEMI_TOUR, 20, true}
        },
        {}
    );
    std::vector<engines::EvenementJeu> evs;
    engines::ContexteMoteur ctx{gs, paquet, evs};

    auto jHT = makeJoueur(1, {2, 2}, board::Orientation::NORD, 3);
    auto t = jHT->getTableau();
    t.horsTensionActif = true; // registres vides en Hors Tension
    jHT->setTableau(t);
    gs.joueurs.push_back(jHT);

    // 7 degats -> verrouille registres 4, 3, 2 ; en Hors Tension, chacun doit recevoir une carte revelee
    engines::CombatEtDegats::appliquerDegats(ctx, *jHT, 7);
    BOOST_CHECK_EQUAL(jHT->getTableau().getDegats(), 7);
    BOOST_CHECK(jHT->getTableau().estVerrouille(4));
    BOOST_CHECK(jHT->getTableau().estVerrouille(3));
    BOOST_CHECK(jHT->getTableau().estVerrouille(2));
    BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::REGISTRE_VERROUILLE), 3);

    BOOST_CHECK(jHT->getTableau().getRegistre(4).has_value());
    BOOST_CHECK(jHT->getTableau().estRevele(4));
    BOOST_CHECK(jHT->getTableau().getRegistre(3).has_value());
    BOOST_CHECK(jHT->getTableau().estRevele(3));
    BOOST_CHECK(jHT->getTableau().getRegistre(2).has_value());
    BOOST_CHECK(jHT->getTableau().estRevele(2));
}

BOOST_AUTO_TEST_CASE(DetruireRobotIdempotenceEtElimination) {
    state::GameState gs = makeState();
    players::PaquetCartes<players::CarteProgramme> paquet;
    std::vector<engines::EvenementJeu> evs;
    engines::ContexteMoteur ctx{gs, paquet, evs};

    auto j1 = makeJoueur(1, {1, 1}, board::Orientation::NORD, 2);
    auto j2 = makeJoueur(2, {2, 2}, board::Orientation::EST, 1);
    gs.joueurs = {j1, j2};

    // Destruction non fatale : ajoute a ordreDestructionTour
    engines::CombatEtDegats::detruireRobot(ctx, *j1);
    BOOST_CHECK(j1->getRobot().estDetruit());
    BOOST_CHECK_EQUAL(j1->getTableau().getVies(), 1);
    BOOST_REQUIRE_EQUAL(gs.ordreDestructionTour.size(), 1u);
    BOOST_CHECK_EQUAL(gs.ordreDestructionTour[0], 1);
    BOOST_REQUIRE_EQUAL(evs.size(), 1u);
    BOOST_CHECK_EQUAL(evs[0].type, engines::TypeEvenement::ROBOT_DETRUIT);
    BOOST_CHECK_EQUAL(evs[0].valeur, 1);

    // Double destruction sans reapparition : strictement idempotente
    engines::CombatEtDegats::detruireRobot(ctx, *j1);
    BOOST_CHECK_EQUAL(j1->getTableau().getVies(), 1);
    BOOST_CHECK_EQUAL(gs.ordreDestructionTour.size(), 1u);
    BOOST_CHECK_EQUAL(evs.size(), 1u);

    // Destruction fatale (1 -> 0 vie) : joueur elimine, NON ajoute a ordreDestructionTour
    evs.clear();
    engines::CombatEtDegats::detruireRobot(ctx, *j2);
    BOOST_CHECK(j2->getRobot().estDetruit());
    BOOST_CHECK(j2->estElimine());
    BOOST_CHECK_EQUAL(j2->getTableau().getVies(), 0);
    BOOST_CHECK_EQUAL(gs.ordreDestructionTour.size(), 1u); // seul J1
    BOOST_REQUIRE_EQUAL(evs.size(), 1u);
    BOOST_CHECK_EQUAL(evs[0].type, engines::TypeEvenement::ROBOT_DETRUIT);
    BOOST_CHECK_EQUAL(evs[0].valeur, 0);
}

BOOST_AUTO_TEST_CASE(ExecuterTirsLasersPlateauEtRobots) {
    state::GameState gs = makeState();
    gs.degatsEnAttenteValidation[1] = 99; // doit etre nettoye par executerTirsLasers
    players::PaquetCartes<players::CarteProgramme> paquet;
    std::vector<engines::EvenementJeu> evs;
    engines::ContexteMoteur ctx{gs, paquet, evs};

    // Laser triple en (1,1) oriente OUEST -> tire vers EST sur J1 en (3,1)
    // J2 en (5,1) est protege derriere J1
    gs.plateau.Grille[1][1].ajouterElement(board::TypeCase::LASER_TRIPLE, board::Orientation::OUEST);
    // Laser double en (4,4) oriente NORD -> tire vers SUD sur sa propre case (J3 en (4,4))
    gs.plateau.Grille[4][4].ajouterElement(board::TypeCase::LASER_DOUBLE, board::Orientation::NORD);
    // Laser simple en (8,8) oriente OUEST -> bloque par mur en (8,8) EST
    gs.plateau.Grille[8][8].ajouterElement(board::TypeCase::LASER_SIMPLE, board::Orientation::OUEST);
    gs.plateau.Grille[8][8].ajouterElement(board::TypeCase::MUR, board::Orientation::EST);

    auto j1 = makeJoueur(1, {3, 1}, board::Orientation::OUEST, 2); // touche par laser triple (3)
    auto j2 = makeJoueur(2, {5, 1}, board::Orientation::NORD, 2);  // protege par J1
    auto j3 = makeJoueur(3, {4, 4}, board::Orientation::EST, 2);   // touche par laser double (2)
    auto j4 = makeJoueur(4, {9, 8}, board::Orientation::EST, 2);   // protege par mur (tire vers bord)

    // Lasers robots :
    // J5 en (2,6) tire EST a travers JDetruit (3,6) et touche J6 en (5,6)
    auto j5 = makeJoueur(5, {2, 6}, board::Orientation::EST, 2);
    auto jDet = makeJoueur(6, {3, 6}, board::Orientation::NORD, 2);
    auto rDet = jDet->getRobot();
    rDet.detruire();
    jDet->setRobot(rDet);
    auto j6 = makeJoueur(7, {5, 6}, board::Orientation::EST, 2);

    // J7 hors tension en (2,9) ne tire pas sur J8 en (4,9)
    auto j7HT = makeJoueur(8, {2, 9}, board::Orientation::EST, 2);
    auto t7 = j7HT->getTableau();
    t7.horsTensionActif = true;
    j7HT->setTableau(t7);
    auto j8 = makeJoueur(9, {4, 9}, board::Orientation::SUD, 2);

    // J9 en (5,10) bloque par mur devant lui : ne touche pas J10 en (7,10)
    auto j9 = makeJoueur(10, {5, 10}, board::Orientation::EST, 2);
    gs.plateau.Grille[10][5].ajouterElement(board::TypeCase::MUR, board::Orientation::EST);
    auto j10 = makeJoueur(11, {7, 10}, board::Orientation::SUD, 2);

    // J12 en (3,0) tire SUD sur J1 en (3,1) (+1 => 4 degats au total sur J1)
    auto j12 = makeJoueur(12, {3, 0}, board::Orientation::SUD, 2);

    gs.joueurs = {nullptr, j1, j2, j3, j4, j5, jDet, j6, j7HT, j8, j9, j10, j12};

    engines::CombatEtDegats::executerTirsLasers(ctx);

    BOOST_CHECK(gs.degatsEnAttenteValidation.empty());
    BOOST_CHECK_EQUAL(j1->getTableau().getDegats(), 4);  // 3 (plateau) + 1 (J12)
    BOOST_CHECK_EQUAL(j2->getTableau().getDegats(), 0);  // protege par J1
    BOOST_CHECK_EQUAL(j3->getTableau().getDegats(), 2);  // laser double sur sa propre case
    BOOST_CHECK_EQUAL(j4->getTableau().getDegats(), 0);  // protege par mur
    BOOST_CHECK_EQUAL(j6->getTableau().getDegats(), 1);  // touche par J5 a travers jDet
    BOOST_CHECK_EQUAL(j8->getTableau().getDegats(), 0);  // J7 hors tension ne tire pas
    BOOST_CHECK_EQUAL(j10->getTableau().getDegats(), 0); // J9 bloque par mur

    // J1 tire aussi OUEST mais s'arrete au mur ? Non, pas de mur entre (3,1) et (1,1) -> ne touche personne
    BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::LASER_TIRE), 4);
}

BOOST_AUTO_TEST_CASE(VerifierFinPartieParEliminationTousCas) {
    // 0 joueur ou 1 seul joueur (solo) : ne termine pas
    {
        state::GameState gsVide = makeState();
        engines::CombatEtDegats::verifierFinPartieParElimination(gsVide);
        BOOST_CHECK(gsVide.etatTour != state::EtatTour::PARTIE_TERMINEE);

        state::GameState gsSolo = makeState();
        gsSolo.joueurs = {makeJoueur(1, {0, 0}, board::Orientation::NORD, 0)};
        engines::CombatEtDegats::verifierFinPartieParElimination(gsSolo);
        BOOST_CHECK(gsSolo.etatTour != state::EtatTour::PARTIE_TERMINEE);
    }

    // 2 vivants sur 3 : la partie continue
    {
        state::GameState gs = makeState();
        gs.joueurs = {
            nullptr,
            makeJoueur(1, {0, 0}, board::Orientation::NORD, 2),
            makeJoueur(2, {1, 0}, board::Orientation::NORD, 0),
            makeJoueur(3, {2, 0}, board::Orientation::NORD, 1)
        };
        engines::CombatEtDegats::verifierFinPartieParElimination(gs);
        BOOST_CHECK(gs.etatTour != state::EtatTour::PARTIE_TERMINEE);
        BOOST_CHECK_EQUAL(gs.idGagnant, -1);
    }

    // 1 seul survivant sur 3 -> PARTIE_TERMINEE avec idGagnant = 3
    {
        state::GameState gs = makeState();
        gs.joueurs = {
            makeJoueur(1, {0, 0}, board::Orientation::NORD, 0),
            makeJoueur(2, {1, 0}, board::Orientation::NORD, 0),
            makeJoueur(3, {2, 0}, board::Orientation::NORD, 1)
        };
        engines::CombatEtDegats::verifierFinPartieParElimination(gs);
        BOOST_CHECK(gs.etatTour == state::EtatTour::PARTIE_TERMINEE);
        BOOST_CHECK_EQUAL(gs.idGagnant, 3);
    }

    // 0 survivant -> PARTIE_TERMINEE avec idGagnant = -1
    {
        state::GameState gs = makeState();
        gs.joueurs = {
            makeJoueur(1, {0, 0}, board::Orientation::NORD, 0),
            makeJoueur(2, {1, 0}, board::Orientation::NORD, 0)
        };
        engines::CombatEtDegats::verifierFinPartieParElimination(gs);
        BOOST_CHECK(gs.etatTour == state::EtatTour::PARTIE_TERMINEE);
        BOOST_CHECK_EQUAL(gs.idGagnant, -1);
    }
}

BOOST_AUTO_TEST_CASE(PositionsEtDirectionsRespawnValides) {
    state::GameState gs = makeState();

    // Joueur inconnu -> vecteurs vides
    BOOST_CHECK(engines::CombatEtDegats::getPositionsRespawnValides(gs, 99).empty());
    BOOST_CHECK(engines::CombatEtDegats::getDirectionsRespawnValides(gs, 99, {0, 0}).empty());

    // Archive libre (J1 detruit) -> retourne uniquement l'archive et les 4 directions (meme si ennemi juste devant)
    auto j1 = makeJoueur(1, {5, 5}, board::Orientation::NORD, 2);
    auto r1 = j1->getRobot();
    r1.detruire();
    j1->setRobot(r1);
    auto jEnnemi = makeJoueur(2, {5, 4}, board::Orientation::SUD, 2);
    gs.joueurs = {j1, jEnnemi};

    auto posLibre = engines::CombatEtDegats::getPositionsRespawnValides(gs, 1);
    BOOST_REQUIRE_EQUAL(posLibre.size(), 1u);
    BOOST_CHECK_EQUAL(posLibre[0].PosX, 5);
    BOOST_CHECK_EQUAL(posLibre[0].PosY, 5);
    BOOST_CHECK_EQUAL(engines::CombatEtDegats::getDirectionsRespawnValides(gs, 1, {5, 5}).size(), 4u);

    // Archive occupee par J2 -> exclut archive, puits, robots vivants, mais autorise case avec robot detruit
    auto r2 = jEnnemi->getRobot();
    r2.setPosition({5, 5});
    jEnnemi->setRobot(r2);
    gs.plateau.Grille[4][4].ajouterElement(board::TypeCase::WELL, board::Orientation::NORD); // puits en (4,4)
    auto j3 = makeJoueur(3, {6, 5}, board::Orientation::OUEST, 2); // robot vivant en (6,5)
    auto jDet = makeJoueur(4, {4, 5}, board::Orientation::EST, 2);
    auto rDet = jDet->getRobot();
    rDet.detruire();
    jDet->setRobot(rDet);
    gs.joueurs.push_back(j3);
    gs.joueurs.push_back(jDet);

    auto posAdj = engines::CombatEtDegats::getPositionsRespawnValides(gs, 1);
    BOOST_CHECK_EQUAL(posAdj.size(), 6u); // 8 voisines - 1 puits (4,4) - 1 vivant (6,5)
    BOOST_CHECK(!contientPos(posAdj, 5, 5));
    BOOST_CHECK(!contientPos(posAdj, 4, 4));
    BOOST_CHECK(!contientPos(posAdj, 6, 5));
    BOOST_CHECK(contientPos(posAdj, 4, 5)); // robot detruit ne bloque pas

    // Archive sur un puits -> cherche les cases adjacentes meme sans occupant
    gs.plateau.Grille[1][1].ajouterElement(board::TypeCase::WELL, board::Orientation::NORD);
    auto jPuits = makeJoueur(5, {1, 1}, board::Orientation::NORD, 2);
    gs.joueurs.push_back(jPuits);
    auto posPuits = engines::CombatEtDegats::getPositionsRespawnValides(gs, 5);
    BOOST_CHECK_EQUAL(posPuits.size(), 8u);
    BOOST_CHECK(!contientPos(posPuits, 1, 1));

    // Filtrage des directions hors archive :
    // Test sur (2,8) :
    // - NORD : robot a distance 2 en (2,6) -> EXCLU
    // - EST  : robot a distance 2 en (4,8) mais mur entre (2,8) et (3,8) -> VALIDE
    // - SUD  : robot a distance 4 (hors portee 3) -> pas possible sur 12x12 depuis y=8, donc OUEST=4
    // - OUEST: libre -> VALIDE
    state::GameState gsDir = makeState();
    auto jResp = makeJoueur(1, {0, 0}, board::Orientation::NORD, 2); // archive en (0,0)
    auto rNord = makeJoueur(2, {2, 6}, board::Orientation::SUD, 2);
    auto rEstMur = makeJoueur(3, {4, 8}, board::Orientation::OUEST, 2);
    gsDir.plateau.Grille[8][2].ajouterElement(board::TypeCase::MUR, board::Orientation::EST);
    auto rDetSud = makeJoueur(4, {2, 9}, board::Orientation::NORD, 2);
    auto rd = rDetSud->getRobot();
    rd.detruire();
    rDetSud->setRobot(rd);
    auto rLoin = makeJoueur(5, {6, 8}, board::Orientation::OUEST, 2); // distance 4
    gsDir.joueurs = {jResp, rNord, rEstMur, rDetSud, rLoin};

    auto dirs = engines::CombatEtDegats::getDirectionsRespawnValides(gsDir, 1, {2, 8});
    BOOST_CHECK_EQUAL(dirs.size(), 3u);
    BOOST_CHECK(!contientDir(dirs, board::Orientation::NORD));
    BOOST_CHECK(contientDir(dirs, board::Orientation::EST));
    BOOST_CHECK(contientDir(dirs, board::Orientation::SUD));
    BOOST_CHECK(contientDir(dirs, board::Orientation::OUEST));

    // Robot a distance 4 a l'EST sans mur -> reste valide
    state::GameState gsLoin = makeState();
    gsLoin.joueurs = {
        makeJoueur(1, {0, 0}, board::Orientation::NORD, 2),
        makeJoueur(2, {6, 5}, board::Orientation::OUEST, 2) // distance 4 depuis (2,5)
    };
    BOOST_CHECK_EQUAL(engines::CombatEtDegats::getDirectionsRespawnValides(gsLoin, 1, {2, 5}).size(), 4u);

    // Si les 4 directions sont exposees -> fallback renvoie les 4 directions
    state::GameState gsEntoure = makeState();
    gsEntoure.joueurs = {
        makeJoueur(1, {0, 0}, board::Orientation::NORD, 2),
        makeJoueur(2, {5, 4}, board::Orientation::SUD, 2),
        makeJoueur(3, {6, 5}, board::Orientation::OUEST, 2),
        makeJoueur(4, {5, 6}, board::Orientation::NORD, 2),
        makeJoueur(5, {4, 5}, board::Orientation::EST, 2)
    };
    BOOST_CHECK_EQUAL(engines::CombatEtDegats::getDirectionsRespawnValides(gsEntoure, 1, {5, 5}).size(), 4u);
}

BOOST_AUTO_TEST_CASE(LasersPlateauToutesOrientationsEtCumul) {
    state::GameState gs = makeState();
    players::PaquetCartes<players::CarteProgramme> paquet;
    std::vector<engines::EvenementJeu> evs;
    engines::ContexteMoteur ctx{gs, paquet, evs};

    // 4 lasers pointant vers la case centrale (5,5) depuis les 4 directions
    gs.plateau.Grille[3][5].ajouterElement(board::TypeCase::LASER_SIMPLE, board::Orientation::NORD);  // tire SUD (+1)
    gs.plateau.Grille[7][5].ajouterElement(board::TypeCase::LASER_DOUBLE, board::Orientation::SUD);   // tire NORD (+2)
    gs.plateau.Grille[5][3].ajouterElement(board::TypeCase::LASER_SIMPLE, board::Orientation::OUEST); // tire EST (+1)
    gs.plateau.Grille[5][7].ajouterElement(board::TypeCase::LASER_TRIPLE, board::Orientation::EST);   // tire OUEST (+3)

    // Un robot au centre subit 1 + 2 + 1 + 3 = 7 degats cumules
    auto cible = makeJoueur(1, {5, 5}, board::Orientation::NORD, 3);
    gs.joueurs = {cible};

    engines::CombatEtDegats::executerTirsLasers(ctx);
    BOOST_CHECK_EQUAL(cible->getTableau().getDegats(), 7);
    BOOST_CHECK(cible->getTableau().estVerrouille(4));
    BOOST_CHECK(cible->getTableau().estVerrouille(3));
    BOOST_CHECK(cible->getTableau().estVerrouille(2));
    BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::LASER_TIRE), 4);
    BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::DEGAT_RECU), 1);
    BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::REGISTRE_VERROUILLE), 3);

    // Tous les LASER_TIRE du plateau ont idJoueur == -1
    for (const auto& e : evs) {
        if (e.type == engines::TypeEvenement::LASER_TIRE) {
            BOOST_CHECK_EQUAL(e.idJoueur, -1);
            BOOST_CHECK_EQUAL(e.posArrivee.PosX, 5);
            BOOST_CHECK_EQUAL(e.posArrivee.PosY, 5);
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()
