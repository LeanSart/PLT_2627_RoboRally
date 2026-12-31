#include <boost/test/unit_test.hpp>

#include "../../../src/client/engines/MouvementPlateau.h"
#include "../../../src/client/engines/ContexteMoteur.h"
#include "../../../src/client/engines/EvenementJeu.h"
#include "../../../src/client/engines/TypeEvenement.h"
#include "../../../src/client/state/GameState.h"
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

#include <array>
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

state::GameState makeState(int phase = 1) {
    state::GameState gs;
    gs.etatTour = state::EtatTour::EXECUTION_PHASES;
    gs.etatPhase = state::EtatPhase::ETAPE_A_REVELATION;
    gs.numeroTour = 1;
    gs.phaseCourante = phase;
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

} // namespace

BOOST_AUTO_TEST_SUITE(MouvementPlateauUnitSuite)

BOOST_AUTO_TEST_CASE(OrientationSelonCarteEtEvenements) {
    state::GameState gs = makeState();
    players::PaquetCartes<players::CarteProgramme> paquet;
    std::vector<engines::EvenementJeu> evs;
    engines::ContexteMoteur ctx{gs, paquet, evs};

    auto j1 = makeJoueur(1, {5, 5}, board::Orientation::NORD);
    gs.joueurs.push_back(j1);

    engines::MouvementPlateau::deplacerSelonCarte(ctx, *j1, players::TypeMouvement::TOURNER_A_DROITE);
    BOOST_CHECK_EQUAL(j1->getRobot().getDirection(), board::Orientation::EST);
    BOOST_CHECK_EQUAL(j1->getRobot().getPosition().PosX, 5);
    BOOST_CHECK_EQUAL(j1->getRobot().getPosition().PosY, 5);
    BOOST_REQUIRE_EQUAL(evs.size(), 1u);
    BOOST_CHECK_EQUAL(evs[0].type, engines::TypeEvenement::ROBOT_PIVOTE);
    BOOST_CHECK_EQUAL(evs[0].idJoueur, 1);
    BOOST_CHECK_EQUAL(evs[0].direction, board::Orientation::EST);
    BOOST_CHECK_EQUAL(evs[0].valeur, +1);

    engines::MouvementPlateau::deplacerSelonCarte(ctx, *j1, players::TypeMouvement::TOURNER_A_GAUCHE);
    BOOST_CHECK_EQUAL(j1->getRobot().getDirection(), board::Orientation::NORD);
    BOOST_REQUIRE_EQUAL(evs.size(), 2u);
    BOOST_CHECK_EQUAL(evs[1].type, engines::TypeEvenement::ROBOT_PIVOTE);
    BOOST_CHECK_EQUAL(evs[1].direction, board::Orientation::NORD);
    BOOST_CHECK_EQUAL(evs[1].valeur, -1);

    engines::MouvementPlateau::deplacerSelonCarte(ctx, *j1, players::TypeMouvement::DEMI_TOUR);
    BOOST_CHECK_EQUAL(j1->getRobot().getDirection(), board::Orientation::SUD);
    BOOST_REQUIRE_EQUAL(evs.size(), 3u);
    BOOST_CHECK_EQUAL(evs[2].type, engines::TypeEvenement::ROBOT_PIVOTE);
    BOOST_CHECK_EQUAL(evs[2].direction, board::Orientation::SUD);
    BOOST_CHECK_EQUAL(evs[2].valeur, +2);

    // Position strictement inchangee apres toutes les rotations
    BOOST_CHECK_EQUAL(j1->getRobot().getPosition().PosX, 5);
    BOOST_CHECK_EQUAL(j1->getRobot().getPosition().PosY, 5);
}

BOOST_AUTO_TEST_CASE(DeplacementsAvancerReculerEtObstacles) {
    // 1. AVANCER_1, AVANCER_2, AVANCER_3 et RECULER_1 dans les 4 directions
    struct CasDeplacement {
        board::Orientation dir;
        players::TypeMouvement mov;
        int endX;
        int endY;
        int nbDeplacements;
    };

    const std::array<CasDeplacement, 7> cas = {{
        {board::Orientation::NORD,  players::TypeMouvement::AVANCER_1_CASE,  5, 4, 1},
        {board::Orientation::EST,   players::TypeMouvement::AVANCER_2_CASES, 7, 5, 2},
        {board::Orientation::SUD,   players::TypeMouvement::AVANCER_3_CASES, 5, 8, 3},
        {board::Orientation::OUEST, players::TypeMouvement::AVANCER_2_CASES, 3, 5, 2},
        {board::Orientation::NORD,  players::TypeMouvement::RECULER_1_CASE,  5, 6, 1},
        {board::Orientation::EST,   players::TypeMouvement::RECULER_1_CASE,  4, 5, 1},
        {board::Orientation::OUEST, players::TypeMouvement::RECULER_1_CASE,  6, 5, 1}
    }};

    for (const auto& c : cas) {
        state::GameState gs = makeState();
        players::PaquetCartes<players::CarteProgramme> paquet;
        std::vector<engines::EvenementJeu> evs;
        engines::ContexteMoteur ctx{gs, paquet, evs};

        auto j = makeJoueur(1, {5, 5}, c.dir);
        gs.joueurs.push_back(j);

        engines::MouvementPlateau::deplacerSelonCarte(ctx, *j, c.mov);
        BOOST_CHECK_EQUAL(j->getRobot().getPosition().PosX, c.endX);
        BOOST_CHECK_EQUAL(j->getRobot().getPosition().PosY, c.endY);
        BOOST_CHECK_EQUAL(j->getRobot().getDirection(), c.dir); // direction conservee
        BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::ROBOT_DEPLACE), c.nbDeplacements);
    }

    // 2. AVANCER_3_CASES stoppe par un mur a mi-chemin (entre y=5 et y=4)
    {
        state::GameState gs = makeState();
        players::PaquetCartes<players::CarteProgramme> paquet;
        std::vector<engines::EvenementJeu> evs;
        engines::ContexteMoteur ctx{gs, paquet, evs};

        gs.plateau.Grille[4][5].ajouterElement(board::TypeCase::MUR, board::Orientation::SUD);
        auto j = makeJoueur(1, {5, 6}, board::Orientation::NORD);
        gs.joueurs.push_back(j);

        engines::MouvementPlateau::deplacerSelonCarte(ctx, *j, players::TypeMouvement::AVANCER_3_CASES);
        BOOST_CHECK_EQUAL(j->getRobot().getPosition().PosX, 5);
        BOOST_CHECK_EQUAL(j->getRobot().getPosition().PosY, 5);
        BOOST_CHECK(!j->getRobot().estDetruit());
        BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::ROBOT_DEPLACE), 1);
    }

    // 3. AVANCER_3_CASES interrompu par un puits a l'etape 2 : pas d'etape 3
    {
        state::GameState gs = makeState();
        players::PaquetCartes<players::CarteProgramme> paquet;
        std::vector<engines::EvenementJeu> evs;
        engines::ContexteMoteur ctx{gs, paquet, evs};

        gs.plateau.Grille[4][5].ajouterElement(board::TypeCase::WELL, board::Orientation::NORD);
        auto j = makeJoueur(1, {5, 6}, board::Orientation::NORD, 3);
        gs.joueurs.push_back(j);

        engines::MouvementPlateau::deplacerSelonCarte(ctx, *j, players::TypeMouvement::AVANCER_3_CASES);
        BOOST_CHECK(j->getRobot().estDetruit());
        BOOST_CHECK_EQUAL(j->getRobot().getPosition().PosY, 4);
        BOOST_CHECK_EQUAL(j->getTableau().getVies(), 2);
        BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::ROBOT_DEPLACE), 2);
        BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::ROBOT_DETRUIT), 1);
    }

    // 4. AVANCER_3_CASES sortant du bord du plateau a l'etape 2
    {
        state::GameState gs = makeState();
        players::PaquetCartes<players::CarteProgramme> paquet;
        std::vector<engines::EvenementJeu> evs;
        engines::ContexteMoteur ctx{gs, paquet, evs};

        auto j = makeJoueur(1, {1, 5}, board::Orientation::OUEST, 3);
        gs.joueurs.push_back(j);

        engines::MouvementPlateau::deplacerSelonCarte(ctx, *j, players::TypeMouvement::AVANCER_3_CASES);
        BOOST_CHECK(j->getRobot().estDetruit());
        BOOST_CHECK_EQUAL(j->getRobot().getPosition().PosX, -1);
        BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::ROBOT_DEPLACE), 2);
        BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::ROBOT_DETRUIT), 1);
    }
}

BOOST_AUTO_TEST_CASE(PousseesEnChaineMursPuitsEtRobotsInactifs) {
    // 1. Poussee en chaine de 3 robots (J1 -> J2 -> J3 vers le NORD)
    {
        state::GameState gs = makeState();
        players::PaquetCartes<players::CarteProgramme> paquet;
        std::vector<engines::EvenementJeu> evs;
        engines::ContexteMoteur ctx{gs, paquet, evs};

        auto j1 = makeJoueur(1, {3, 6}, board::Orientation::NORD);
        auto j2 = makeJoueur(2, {3, 5}, board::Orientation::EST);
        auto j3 = makeJoueur(3, {3, 4}, board::Orientation::SUD);
        gs.joueurs = {j1, j2, j3};

        BOOST_CHECK(engines::MouvementPlateau::tenterPoussee(ctx, *j1, board::Orientation::NORD));
        BOOST_CHECK_EQUAL(j1->getRobot().getPosition().PosY, 5);
        BOOST_CHECK_EQUAL(j2->getRobot().getPosition().PosY, 4);
        BOOST_CHECK_EQUAL(j3->getRobot().getPosition().PosY, 3);
        BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::ROBOT_POUSSE), 2);
        BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::ROBOT_DEPLACE), 3);

        // Mur devant J3 bloque toute la chaine : aucun des 3 ne bouge
        evs.clear();
        gs.plateau.Grille[3][3].ajouterElement(board::TypeCase::MUR, board::Orientation::NORD);
        BOOST_CHECK(!engines::MouvementPlateau::tenterPoussee(ctx, *j1, board::Orientation::NORD));
        BOOST_CHECK_EQUAL(j1->getRobot().getPosition().PosY, 5);
        BOOST_CHECK_EQUAL(j2->getRobot().getPosition().PosY, 4);
        BOOST_CHECK_EQUAL(j3->getRobot().getPosition().PosY, 3);
        BOOST_CHECK(evs.empty());

        // Reculer en regardant le NORD ne fonctionne que si la voie derriere est libre
        // Ici J1 regarde le NORD, J2 est devant lui -> on fait demi-tour pour reculer contre J2
        engines::MouvementPlateau::deplacerSelonCarte(ctx, *j1, players::TypeMouvement::DEMI_TOUR);
        evs.clear();
        engines::MouvementPlateau::deplacerSelonCarte(ctx, *j1, players::TypeMouvement::RECULER_1_CASE);
        BOOST_CHECK_EQUAL(j1->getRobot().getPosition().PosY, 5);
        BOOST_CHECK(evs.empty());
    }

    // 2. Pousser un robot dans un puits : le pousseur survit, la victime est detruite
    {
        state::GameState gs = makeState();
        players::PaquetCartes<players::CarteProgramme> paquet;
        std::vector<engines::EvenementJeu> evs;
        engines::ContexteMoteur ctx{gs, paquet, evs};

        gs.plateau.Grille[5][6].ajouterElement(board::TypeCase::WELL, board::Orientation::NORD);
        auto j1 = makeJoueur(1, {4, 5}, board::Orientation::EST);
        auto j2 = makeJoueur(2, {5, 5}, board::Orientation::NORD);
        gs.joueurs = {j1, j2};

        BOOST_CHECK(engines::MouvementPlateau::tenterPoussee(ctx, *j1, board::Orientation::EST));
        BOOST_CHECK_EQUAL(j1->getRobot().getPosition().PosX, 5);
        BOOST_CHECK(!j1->getRobot().estDetruit());
        BOOST_CHECK(j2->getRobot().estDetruit());
        BOOST_CHECK_EQUAL(j2->getRobot().getPosition().PosX, 6);
    }

    // 3. Pousser un robot hors plateau : la victime est detruite, le pousseur reste au bord
    {
        state::GameState gs = makeState();
        players::PaquetCartes<players::CarteProgramme> paquet;
        std::vector<engines::EvenementJeu> evs;
        engines::ContexteMoteur ctx{gs, paquet, evs};

        auto j1 = makeJoueur(1, {10, 5}, board::Orientation::EST);
        auto j2 = makeJoueur(2, {11, 5}, board::Orientation::NORD);
        gs.joueurs = {j1, j2};

        BOOST_CHECK(engines::MouvementPlateau::tenterPoussee(ctx, *j1, board::Orientation::EST));
        BOOST_CHECK_EQUAL(j1->getRobot().getPosition().PosX, 11);
        BOOST_CHECK(!j1->getRobot().estDetruit());
        BOOST_CHECK(j2->getRobot().estDetruit());
    }

    // 4. Un robot detruit ou elimine ne bloque pas la poussee
    {
        state::GameState gs = makeState();
        players::PaquetCartes<players::CarteProgramme> paquet;
        std::vector<engines::EvenementJeu> evs;
        engines::ContexteMoteur ctx{gs, paquet, evs};

        auto j1 = makeJoueur(1, {2, 2}, board::Orientation::EST);
        auto jDetruit = makeJoueur(2, {3, 2}, board::Orientation::NORD);
        auto rDet = jDetruit->getRobot();
        rDet.detruire();
        jDetruit->setRobot(rDet);
        auto jElim = makeJoueur(3, {4, 2}, board::Orientation::NORD, 0);
        gs.joueurs = {j1, jDetruit, jElim};

        engines::MouvementPlateau::deplacerSelonCarte(ctx, *j1, players::TypeMouvement::AVANCER_2_CASES);
        BOOST_CHECK_EQUAL(j1->getRobot().getPosition().PosX, 4);
        BOOST_CHECK_EQUAL(jDetruit->getRobot().getPosition().PosX, 3);
        BOOST_CHECK_EQUAL(jElim->getRobot().getPosition().PosX, 4);
        BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::ROBOT_POUSSE), 0);
    }
}

BOOST_AUTO_TEST_CASE(TapisRoulantsExpressEtNormaux) {
    state::GameState gs = makeState();
    players::PaquetCartes<players::CarteProgramme> paquet;
    std::vector<engines::EvenementJeu> evs;
    engines::ContexteMoteur ctx{gs, paquet, evs};

    // J1 sur express (2 cases), J2 sur express->simple (1+1=2 cases),
    // J3 sur simple (0+1=1 case), J4 hors tapis (0 case),
    // J5 sur express bloque par mur (0 case),
    // J6 detruit sur express (ignore)
    auto j1 = makeJoueur(1, {1, 2}, board::Orientation::NORD);
    auto j2 = makeJoueur(2, {1, 4}, board::Orientation::NORD);
    auto j3 = makeJoueur(3, {1, 6}, board::Orientation::NORD);
    auto j4 = makeJoueur(4, {1, 8}, board::Orientation::NORD);
    auto j5 = makeJoueur(5, {1, 10}, board::Orientation::NORD);
    auto j6 = makeJoueur(6, {5, 10}, board::Orientation::NORD);
    auto r6 = j6->getRobot();
    r6.detruire();
    j6->setRobot(r6);
    gs.joueurs = {j1, j2, j3, j4, j5, j6};

    gs.plateau.Grille[2][1].ajouterElement(board::TypeCase::CONV_DOUBLE_STRAIGHT, board::Orientation::EST);
    gs.plateau.Grille[2][2].ajouterElement(board::TypeCase::CONV_DOUBLE_STRAIGHT, board::Orientation::EST);

    gs.plateau.Grille[4][1].ajouterElement(board::TypeCase::CONV_DOUBLE_STRAIGHT, board::Orientation::EST);
    gs.plateau.Grille[4][2].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::EST);

    gs.plateau.Grille[6][1].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::EST);

    gs.plateau.Grille[10][1].ajouterElement(board::TypeCase::CONV_DOUBLE_STRAIGHT, board::Orientation::EST);
    gs.plateau.Grille[10][1].ajouterElement(board::TypeCase::MUR, board::Orientation::EST);

    gs.plateau.Grille[10][5].ajouterElement(board::TypeCase::CONV_DOUBLE_STRAIGHT, board::Orientation::EST);

    // Phase express uniquement
    engines::MouvementPlateau::activerTapis(ctx, true);
    BOOST_CHECK_EQUAL(j1->getRobot().getPosition().PosX, 2);
    BOOST_CHECK_EQUAL(j2->getRobot().getPosition().PosX, 2);
    BOOST_CHECK_EQUAL(j3->getRobot().getPosition().PosX, 1); // simple ne bouge pas encore
    BOOST_CHECK_EQUAL(j4->getRobot().getPosition().PosX, 1);
    BOOST_CHECK_EQUAL(j5->getRobot().getPosition().PosX, 1); // bloque par mur
    BOOST_CHECK_EQUAL(j6->getRobot().getPosition().PosX, 5); // detruit ignore

    // Phase tous tapis (express + simple)
    engines::MouvementPlateau::activerTapis(ctx, false);
    BOOST_CHECK_EQUAL(j1->getRobot().getPosition().PosX, 3);
    BOOST_CHECK_EQUAL(j2->getRobot().getPosition().PosX, 3);
    BOOST_CHECK_EQUAL(j3->getRobot().getPosition().PosX, 2);
    BOOST_CHECK_EQUAL(j4->getRobot().getPosition().PosX, 1);
    BOOST_CHECK_EQUAL(j5->getRobot().getPosition().PosX, 1);
    BOOST_CHECK_EQUAL(j6->getRobot().getPosition().PosX, 5);
}

BOOST_AUTO_TEST_CASE(TapisRoulantsSortiesEtVirages) {
    // 1. Sortie d'un tapis virage RIGHT (+1) et LEFT (-1) depuis sa propre case
    {
        state::GameState gs = makeState();
        players::PaquetCartes<players::CarteProgramme> paquet;
        std::vector<engines::EvenementJeu> evs;
        engines::ContexteMoteur ctx{gs, paquet, evs};

        auto jR = makeJoueur(1, {5, 5}, board::Orientation::NORD);
        auto jL = makeJoueur(2, {8, 5}, board::Orientation::NORD);
        gs.joueurs = {jR, jL};

        // RIGHT oriente NORD -> sort vers EST (5,5 -> 6,5)
        gs.plateau.Grille[5][5].ajouterElement(board::TypeCase::CONV_SIMPLE_RIGHT, board::Orientation::NORD);
        // LEFT oriente NORD -> sort vers OUEST (8,5 -> 7,5)
        gs.plateau.Grille[5][8].ajouterElement(board::TypeCase::CONV_DOUBLE_LEFT, board::Orientation::NORD);

        engines::MouvementPlateau::activerTapis(ctx, false);
        BOOST_CHECK_EQUAL(jR->getRobot().getPosition().PosX, 6);
        BOOST_CHECK_EQUAL(jR->getRobot().getPosition().PosY, 5);
        BOOST_CHECK_EQUAL(jR->getRobot().getDirection(), board::Orientation::NORD); // pas de tapis cible
        BOOST_CHECK_EQUAL(jL->getRobot().getPosition().PosX, 7);
        BOOST_CHECK_EQUAL(jL->getRobot().getPosition().PosY, 5);
        BOOST_CHECK_EQUAL(jL->getRobot().getDirection(), board::Orientation::NORD);
    }

    // 2. Rotations a l'arrivee sur tapis virage et tapis fusion (STRAIGHT_RIGHT / STRAIGHT_LEFT)
    struct CasRotationArrivee {
        board::TypeCase typeCible;
        board::Orientation orientCible;
        board::Orientation dirEntree;
        board::Orientation dirRobotAttendue;
        int rotAttendue;
    };

    const std::array<CasRotationArrivee, 6> cas = {{
        // Virage simple droit : tourne toujours +1
        {board::TypeCase::CONV_SIMPLE_RIGHT, board::Orientation::EST, board::Orientation::EST, board::Orientation::EST, +1},
        // Virage double gauche : tourne toujours -1
        {board::TypeCase::CONV_DOUBLE_LEFT, board::Orientation::SUD, board::Orientation::EST, board::Orientation::OUEST, -1},
        // Fusion droite entree par le cote : tourne +1
        {board::TypeCase::CONV_SIMPLE_STRAIGHT_RIGHT, board::Orientation::SUD, board::Orientation::EST, board::Orientation::EST, +1},
        // Fusion droite entree tout droit : ne tourne pas
        {board::TypeCase::CONV_DOUBLE_STRAIGHT_RIGHT, board::Orientation::EST, board::Orientation::EST, board::Orientation::NORD, 0},
        // Fusion gauche entree par le cote : tourne -1
        {board::TypeCase::CONV_DOUBLE_STRAIGHT_LEFT, board::Orientation::NORD, board::Orientation::EST, board::Orientation::OUEST, -1},
        // Fusion gauche entree tout droit : ne tourne pas
        {board::TypeCase::CONV_SIMPLE_STRAIGHT_LEFT, board::Orientation::EST, board::Orientation::EST, board::Orientation::NORD, 0}
    }};

    for (const auto& c : cas) {
        state::GameState gs = makeState();
        players::PaquetCartes<players::CarteProgramme> paquet;
        std::vector<engines::EvenementJeu> evs;
        engines::ContexteMoteur ctx{gs, paquet, evs};

        auto j = makeJoueur(1, {4, 5}, board::Orientation::NORD);
        gs.joueurs.push_back(j);
        gs.plateau.Grille[5][4].ajouterElement(board::TypeCase::CONV_DOUBLE_STRAIGHT, c.dirEntree);
        gs.plateau.Grille[5][5].ajouterElement(c.typeCible, c.orientCible);

        engines::MouvementPlateau::activerTapis(ctx, false);
        BOOST_CHECK_EQUAL(j->getRobot().getPosition().PosX, 5);
        BOOST_CHECK_EQUAL(j->getRobot().getPosition().PosY, 5);
        BOOST_CHECK_EQUAL(j->getRobot().getDirection(), c.dirRobotAttendue);
        if (c.rotAttendue == 0) {
            BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::ROBOT_PIVOTE), 0);
        } else {
            BOOST_REQUIRE_EQUAL(compterEvenements(evs, engines::TypeEvenement::ROBOT_PIVOTE), 1);
            BOOST_CHECK_EQUAL(evs.back().valeur, c.rotAttendue);
        }
    }

    // 3. Chute dans un puits et hors plateau via tapis (pas d'evenement pivot)
    {
        state::GameState gs = makeState();
        players::PaquetCartes<players::CarteProgramme> paquet;
        std::vector<engines::EvenementJeu> evs;
        engines::ContexteMoteur ctx{gs, paquet, evs};

        auto jPuits = makeJoueur(1, {4, 4}, board::Orientation::NORD);
        auto jBord = makeJoueur(2, {0, 0}, board::Orientation::NORD);
        gs.joueurs = {jPuits, jBord};

        gs.plateau.Grille[4][4].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::EST);
        gs.plateau.Grille[4][5].ajouterElement(board::TypeCase::WELL, board::Orientation::NORD);
        gs.plateau.Grille[4][5].ajouterElement(board::TypeCase::CONV_SIMPLE_RIGHT, board::Orientation::SUD);

        gs.plateau.Grille[0][0].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::NORD);

        engines::MouvementPlateau::activerTapis(ctx, false);
        BOOST_CHECK(jPuits->getRobot().estDetruit());
        BOOST_CHECK(jBord->getRobot().estDetruit());
        BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::ROBOT_DETRUIT), 2);
        BOOST_CHECK_EQUAL(compterEvenements(evs, engines::TypeEvenement::ROBOT_PIVOTE), 0);
    }
}

BOOST_AUTO_TEST_CASE(TapisRoulantsCollisionsEchangesEtTrains) {
    // 1. Collision frontale a 2 + echange frontal + train qui avance + train bloque
    state::GameState gs = makeState();
    players::PaquetCartes<players::CarteProgramme> paquet;
    std::vector<engines::EvenementJeu> evs;
    engines::ContexteMoteur ctx{gs, paquet, evs};

    // Collision frontale a 2 vers (5,2)
    auto c1 = makeJoueur(1, {4, 2}, board::Orientation::NORD);
    auto c2 = makeJoueur(2, {6, 2}, board::Orientation::NORD);
    gs.plateau.Grille[2][4].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::EST);
    gs.plateau.Grille[2][6].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::OUEST);

    // Echange frontal entre (2,5) et (3,5)
    auto s1 = makeJoueur(4, {2, 5}, board::Orientation::NORD);
    auto s2 = makeJoueur(5, {3, 5}, board::Orientation::NORD);
    gs.plateau.Grille[5][2].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::EST);
    gs.plateau.Grille[5][3].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::OUEST);

    // Train valide : (7,5) -> (8,5) et (8,5) -> (9,5)
    auto t1 = makeJoueur(6, {7, 5}, board::Orientation::NORD);
    auto t2 = makeJoueur(7, {8, 5}, board::Orientation::NORD);
    gs.plateau.Grille[5][7].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::EST);
    gs.plateau.Grille[5][8].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::EST);

    // Train bloque : (2,9)->(3,9)->(4,9) ou J10 est immobile en (4,9)
    auto b1 = makeJoueur(8, {2, 9}, board::Orientation::NORD);
    auto b2 = makeJoueur(9, {3, 9}, board::Orientation::NORD);
    auto b3 = makeJoueur(10, {4, 9}, board::Orientation::NORD);
    gs.plateau.Grille[9][2].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::EST);
    gs.plateau.Grille[9][3].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::EST);

    // Robot detruit en (9,9) ne bloque pas le robot sur tapis en (8,9)
    auto m1 = makeJoueur(11, {8, 9}, board::Orientation::NORD);
    auto mDet = makeJoueur(12, {9, 9}, board::Orientation::NORD);
    auto rDet = mDet->getRobot();
    rDet.detruire();
    mDet->setRobot(rDet);
    gs.plateau.Grille[9][8].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::EST);

    gs.joueurs = {c1, c2, s1, s2, t1, t2, b1, b2, b3, m1, mDet};
    engines::MouvementPlateau::activerTapis(ctx, false);

    // Collision frontale a 2 annulee
    BOOST_CHECK_EQUAL(c1->getRobot().getPosition().PosX, 4);
    BOOST_CHECK_EQUAL(c2->getRobot().getPosition().PosX, 6);

    // Echange frontal annule
    BOOST_CHECK_EQUAL(s1->getRobot().getPosition().PosX, 2);
    BOOST_CHECK_EQUAL(s2->getRobot().getPosition().PosX, 3);

    // Train valide avance ensemble
    BOOST_CHECK_EQUAL(t1->getRobot().getPosition().PosX, 8);
    BOOST_CHECK_EQUAL(t2->getRobot().getPosition().PosX, 9);

    // Train bloque : les 3 restent immobiles
    BOOST_CHECK_EQUAL(b1->getRobot().getPosition().PosX, 2);
    BOOST_CHECK_EQUAL(b2->getRobot().getPosition().PosX, 3);
    BOOST_CHECK_EQUAL(b3->getRobot().getPosition().PosX, 4);

    // Robot detruit ne bloque pas
    BOOST_CHECK_EQUAL(m1->getRobot().getPosition().PosX, 9);
}

BOOST_AUTO_TEST_CASE(TapisRoulantsCollisionATrois) {
    // 3 robots convergent simultanement vers (5,2) : tous doivent rester sur place
    state::GameState gs = makeState();
    players::PaquetCartes<players::CarteProgramme> paquet;
    std::vector<engines::EvenementJeu> evs;
    engines::ContexteMoteur ctx{gs, paquet, evs};

    auto c1 = makeJoueur(1, {4, 2}, board::Orientation::NORD);
    auto c2 = makeJoueur(2, {6, 2}, board::Orientation::NORD);
    auto c3 = makeJoueur(3, {5, 1}, board::Orientation::NORD);
    gs.plateau.Grille[2][4].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::EST);
    gs.plateau.Grille[2][6].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::OUEST);
    gs.plateau.Grille[1][5].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::SUD);

    gs.joueurs = {c1, c2, c3};
    engines::MouvementPlateau::activerTapis(ctx, false);

    BOOST_CHECK_EQUAL(c1->getRobot().getPosition().PosX, 4);
    BOOST_CHECK_EQUAL(c2->getRobot().getPosition().PosX, 6);
    BOOST_CHECK_EQUAL(c3->getRobot().getPosition().PosY, 1);
}

BOOST_AUTO_TEST_CASE(EngrenagesHorairesAntihorairesEtCasLimites) {
    state::GameState gs = makeState();
    players::PaquetCartes<players::CarteProgramme> paquet;
    std::vector<engines::EvenementJeu> evs;
    engines::ContexteMoteur ctx{gs, paquet, evs};

    auto jR = makeJoueur(1, {2, 2}, board::Orientation::NORD);
    auto jL = makeJoueur(2, {4, 2}, board::Orientation::NORD);
    auto jSans = makeJoueur(3, {6, 2}, board::Orientation::EST);
    auto jDet = makeJoueur(4, {8, 2}, board::Orientation::NORD);
    auto rDet = jDet->getRobot();
    rDet.detruire();
    jDet->setRobot(rDet);
    auto jElim = makeJoueur(5, {10, 2}, board::Orientation::NORD, 0);

    gs.plateau.Grille[2][2].ajouterElement(board::TypeCase::GEAR_RIGHT, board::Orientation::NORD);
    gs.plateau.Grille[2][4].ajouterElement(board::TypeCase::GEAR_LEFT, board::Orientation::NORD);
    gs.plateau.Grille[2][8].ajouterElement(board::TypeCase::GEAR_RIGHT, board::Orientation::NORD);
    gs.plateau.Grille[2][10].ajouterElement(board::TypeCase::GEAR_LEFT, board::Orientation::NORD);

    gs.joueurs = {nullptr, jR, jL, jSans, jDet, jElim};

    // 4 activations successives verifient le cycle complet dans les deux sens
    const std::array<board::Orientation, 4> cycleR = {
        board::Orientation::EST, board::Orientation::SUD, board::Orientation::OUEST, board::Orientation::NORD
    };
    const std::array<board::Orientation, 4> cycleL = {
        board::Orientation::OUEST, board::Orientation::SUD, board::Orientation::EST, board::Orientation::NORD
    };

    for (size_t step = 0; step < 4; ++step) {
        evs.clear();
        engines::MouvementPlateau::activerEngrenages(ctx);
        BOOST_CHECK_EQUAL(jR->getRobot().getDirection(), cycleR[step]);
        BOOST_CHECK_EQUAL(jL->getRobot().getDirection(), cycleL[step]);
        BOOST_CHECK_EQUAL(jR->getRobot().getPosition().PosX, 2);
        BOOST_CHECK_EQUAL(jL->getRobot().getPosition().PosX, 4);
        BOOST_CHECK_EQUAL(jSans->getRobot().getDirection(), board::Orientation::EST);
        BOOST_CHECK_EQUAL(jDet->getRobot().getDirection(), board::Orientation::NORD);
        BOOST_CHECK_EQUAL(jElim->getRobot().getDirection(), board::Orientation::NORD);
        BOOST_REQUIRE_EQUAL(evs.size(), 2u);
        BOOST_CHECK_EQUAL(evs[0].type, engines::TypeEvenement::ROBOT_PIVOTE);
        BOOST_CHECK_EQUAL(evs[0].valeur, +1);
        BOOST_CHECK_EQUAL(evs[1].type, engines::TypeEvenement::ROBOT_PIVOTE);
        BOOST_CHECK_EQUAL(evs[1].valeur, -1);
    }
}

BOOST_AUTO_TEST_CASE(RepoussoirsPariteQuatreDirectionsEtCollisions) {
    // 1. Les 4 orientations de repoussoirs poussent dans le sens oppose au mur support
    struct CasRepoussoir {
        board::Orientation orientRepoussoir;
        int endX;
        int endY;
    };
    const std::array<CasRepoussoir, 4> cas = {{
        {board::Orientation::NORD,  5, 6}, // mur au NORD -> pousse vers le SUD
        {board::Orientation::EST,   4, 5}, // mur a l'EST -> pousse vers l'OUEST
        {board::Orientation::SUD,   5, 4}, // mur au SUD -> pousse vers le NORD
        {board::Orientation::OUEST, 6, 5}  // mur a l'OUEST -> pousse vers l'EST
    }};

    for (const auto& c : cas) {
        state::GameState gs = makeState(1);
        players::PaquetCartes<players::CarteProgramme> paquet;
        std::vector<engines::EvenementJeu> evs;
        engines::ContexteMoteur ctx{gs, paquet, evs};

        gs.plateau.Grille[5][5].ajouterElement(board::TypeCase::PUSHER_ODD, c.orientRepoussoir);
        auto j = makeJoueur(1, {5, 5}, board::Orientation::NORD);
        gs.joueurs = {nullptr, j};

        // Phase impaire (1) : PUSHER_ODD actif
        engines::MouvementPlateau::activerRepoussoirs(ctx);
        BOOST_CHECK_EQUAL(j->getRobot().getPosition().PosX, c.endX);
        BOOST_CHECK_EQUAL(j->getRobot().getPosition().PosY, c.endY);
        BOOST_CHECK_EQUAL(j->getRobot().getDirection(), board::Orientation::NORD);
    }

    // 2. Parite des phases 1..5 pour PUSHER_ODD et PUSHER_EVEN
    for (int phase = 1; phase <= 5; ++phase) {
        state::GameState gs = makeState(phase);
        players::PaquetCartes<players::CarteProgramme> paquet;
        std::vector<engines::EvenementJeu> evs;
        engines::ContexteMoteur ctx{gs, paquet, evs};

        auto jOdd = makeJoueur(1, {3, 5}, board::Orientation::NORD);
        auto jEven = makeJoueur(2, {7, 5}, board::Orientation::NORD);
        gs.joueurs = {jOdd, jEven};

        gs.plateau.Grille[5][3].ajouterElement(board::TypeCase::PUSHER_ODD, board::Orientation::SUD);
        gs.plateau.Grille[5][7].ajouterElement(board::TypeCase::PUSHER_EVEN, board::Orientation::SUD);

        engines::MouvementPlateau::activerRepoussoirs(ctx);
        const bool impair = (phase % 2 == 1);
        BOOST_CHECK_EQUAL(jOdd->getRobot().getPosition().PosY, impair ? 4 : 5);
        BOOST_CHECK_EQUAL(jEven->getRobot().getPosition().PosY, impair ? 5 : 4);
    }

    // 3. Repoussoir : poussee en chaine, mur bloquant, chute dans puits et robot ignore
    {
        state::GameState gs = makeState(2);
        players::PaquetCartes<players::CarteProgramme> paquet;
        std::vector<engines::EvenementJeu> evs;
        engines::ContexteMoteur ctx{gs, paquet, evs};

        // Chaine : J1 en (2,5) pousse J2 en (3,5) -> (3,5), (4,5)
        auto j1 = makeJoueur(1, {2, 5}, board::Orientation::NORD);
        auto j2 = makeJoueur(2, {3, 5}, board::Orientation::NORD);
        gs.plateau.Grille[5][2].ajouterElement(board::TypeCase::PUSHER_EVEN, board::Orientation::OUEST);

        // Bloque par mur : J3 en (6,5) reste sur place
        auto j3 = makeJoueur(3, {6, 5}, board::Orientation::NORD);
        gs.plateau.Grille[5][6].ajouterElement(board::TypeCase::PUSHER_EVEN, board::Orientation::SUD);
        gs.plateau.Grille[5][6].ajouterElement(board::TypeCase::MUR, board::Orientation::NORD);

        // Pousse dans un puits : J4 en (9,5) -> (9,6) puits
        auto j4 = makeJoueur(4, {9, 5}, board::Orientation::NORD);
        gs.plateau.Grille[5][9].ajouterElement(board::TypeCase::PUSHER_EVEN, board::Orientation::NORD);
        gs.plateau.Grille[6][9].ajouterElement(board::TypeCase::WELL, board::Orientation::NORD);

        gs.joueurs = {j1, j2, j3, j4};
        engines::MouvementPlateau::activerRepoussoirs(ctx);

        BOOST_CHECK_EQUAL(j1->getRobot().getPosition().PosX, 3);
        BOOST_CHECK_EQUAL(j2->getRobot().getPosition().PosX, 4);
        BOOST_CHECK_EQUAL(j3->getRobot().getPosition().PosY, 5);
        BOOST_CHECK(j4->getRobot().estDetruit());
    }
}

BOOST_AUTO_TEST_CASE(InteractionsSurPlateauChargeMaelstrom) {
    state::GameState gs = makeState(1);
    gs.plateau.loadPlateau(
        "assets/boards/Maelstrom.json",
        board::Orientation::NORD,
        "assets/boards/Docking_Bay_1.json"
    );
    players::PaquetCartes<players::CarteProgramme> paquet;
    std::vector<engines::EvenementJeu> evs;
    engines::ContexteMoteur ctx{gs, paquet, evs};

    // (1,0) aE_fS (tapis simple SUD) -> (1,1) aE_hS (virage gauche SUD)
    auto jTapis = makeJoueur(1, {1, 0}, board::Orientation::NORD);
    // (2,0) aE_bN_tN (repoussoir pair NORD) -> pousse SUD en phase 2
    auto jRep = makeJoueur(2, {2, 0}, board::Orientation::EST);
    // (1,14) aE_5N_bW (mur OUEST sur Docking_Bay_1) -> bloque vers OUEST
    auto jDock = makeJoueur(3, {1, 14}, board::Orientation::OUEST);
    gs.joueurs = {jTapis, jRep, jDock};

    // Express seul : jTapis ne bouge pas (fS est simple)
    engines::MouvementPlateau::activerTapis(ctx, true);
    BOOST_CHECK_EQUAL(jTapis->getRobot().getPosition().PosY, 0);

    // Tous tapis : jTapis avance vers SUD en (1,1) et pivote a gauche (NORD -> OUEST)
    engines::MouvementPlateau::activerTapis(ctx, false);
    BOOST_CHECK_EQUAL(jTapis->getRobot().getPosition().PosX, 1);
    BOOST_CHECK_EQUAL(jTapis->getRobot().getPosition().PosY, 1);
    BOOST_CHECK_EQUAL(jTapis->getRobot().getDirection(), board::Orientation::OUEST);

    // Phase 1 : PUSHER_EVEN inactif
    engines::MouvementPlateau::activerRepoussoirs(ctx);
    BOOST_CHECK_EQUAL(jRep->getRobot().getPosition().PosY, 0);

    // Phase 2 : PUSHER_EVEN pousse vers SUD
    gs.phaseCourante = 2;
    engines::MouvementPlateau::activerRepoussoirs(ctx);
    BOOST_CHECK_EQUAL(jRep->getRobot().getPosition().PosY, 1);

    // Mur OUEST du quai 5 bloque AVANCER_1_CASE
    engines::MouvementPlateau::deplacerSelonCarte(ctx, *jDock, players::TypeMouvement::AVANCER_1_CASE);
    BOOST_CHECK_EQUAL(jDock->getRobot().getPosition().PosX, 1);
    BOOST_CHECK_EQUAL(jDock->getRobot().getPosition().PosY, 14);
}

BOOST_AUTO_TEST_SUITE_END()
