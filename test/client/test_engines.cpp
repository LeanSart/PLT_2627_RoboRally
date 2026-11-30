//
// Created by npolo on 30/11/2026.
//

#include <boost/test/unit_test.hpp>

#include "../../src/client/engines/GameEngine.h"
#include "../../src/client/engines/CombatEtDegats.h"
#include "../../src/client/engines/MouvementPlateau.h"
#include "../../src/client/engines/ContexteMoteur.h"
#include "../../src/client/engines/EvenementJeu.h"

#include <cstdio>
#include <fstream>

namespace {
players::Joueur makeJoueur(int id, board::Position pos, board::Orientation dir, int vies = 3) {
    players::Joueur j(players::TableauDeBord(vies), board::Robot(id, pos, dir));
    j.setId(id);
    j.setQuaiDepart(id);
    j.setName("J" + std::to_string(id));
    return j;
}
} // namespace

BOOST_AUTO_TEST_SUITE(EnginesSuite)

BOOST_AUTO_TEST_CASE(MouvementsPousseeMursPuitsEtTapis) {
    state::GameState gs;
    players::PaquetCartes<players::CarteProgramme> paquet;
    std::vector<engines::EvenementJeu> evs;
    engines::ContexteMoteur ctx{gs, paquet, evs};

    // Deux robots alignes : J1 en (2,5) pousse J2 en (2,4) vers le NORD
    gs.joueurs.push_back(makeJoueur(1, {2, 5}, board::Orientation::NORD));
    gs.joueurs.push_back(makeJoueur(2, {2, 4}, board::Orientation::EST));

    engines::MouvementPlateau::deplacerSelonCarte(ctx, gs.joueurs[0], players::TypeMouvement::AVANCER_1_CASE);
    BOOST_CHECK_EQUAL(gs.joueurs[0].getRobot().getPosition().PosY, 4);
    BOOST_CHECK_EQUAL(gs.joueurs[1].getRobot().getPosition().PosY, 3);

    // Mur devant J2 bloque la poussee
    gs.plateau.Grille[3][2].ajouterElement(board::TypeCase::MUR, board::Orientation::NORD);
    BOOST_CHECK(!engines::MouvementPlateau::tenterPoussee(ctx, gs.joueurs[0], board::Orientation::NORD));

    // Rotations et recul
    engines::MouvementPlateau::deplacerSelonCarte(ctx, gs.joueurs[0], players::TypeMouvement::TOURNER_A_DROITE);
    BOOST_CHECK(gs.joueurs[0].getRobot().getDirection() == board::Orientation::EST);
    engines::MouvementPlateau::deplacerSelonCarte(ctx, gs.joueurs[0], players::TypeMouvement::TOURNER_A_GAUCHE);
    BOOST_CHECK(gs.joueurs[0].getRobot().getDirection() == board::Orientation::NORD);
    engines::MouvementPlateau::deplacerSelonCarte(ctx, gs.joueurs[0], players::TypeMouvement::DEMI_TOUR);
    BOOST_CHECK(gs.joueurs[0].getRobot().getDirection() == board::Orientation::SUD);
    // J1 regarde au SUD : reculer vers le NORD est bloque par J2 contre le mur => reste en y=4
    engines::MouvementPlateau::deplacerSelonCarte(ctx, gs.joueurs[0], players::TypeMouvement::RECULER_1_CASE);
    BOOST_CHECK_EQUAL(gs.joueurs[0].getRobot().getPosition().PosY, 4);
    // En se retournant au NORD, reculer l'envoie bien au SUD => y=5
    engines::MouvementPlateau::deplacerSelonCarte(ctx, gs.joueurs[0], players::TypeMouvement::DEMI_TOUR);
    engines::MouvementPlateau::deplacerSelonCarte(ctx, gs.joueurs[0], players::TypeMouvement::RECULER_1_CASE);
    BOOST_CHECK_EQUAL(gs.joueurs[0].getRobot().getPosition().PosY, 5);

    // Puits detruit le robot
    gs.plateau.Grille[5][5].ajouterElement(board::TypeCase::WELL, board::Orientation::NORD);
    auto r = gs.joueurs[0].getRobot();
    r.setPosition({5, 6});
    r.setDirection(board::Orientation::NORD);
    gs.joueurs[0].setRobot(r);
    engines::MouvementPlateau::deplacerSelonCarte(ctx, gs.joueurs[0], players::TypeMouvement::AVANCER_2_CASES);
    BOOST_CHECK(gs.joueurs[0].getRobot().estDetruit());

    // Tapis, repoussoirs et engrenages sur J2
    auto r2 = gs.joueurs[1].getRobot();
    r2.setPosition({7, 7});
    r2.setDirection(board::Orientation::NORD);
    gs.joueurs[1].setRobot(r2);

    gs.plateau.Grille[7][7].ajouterElement(board::TypeCase::CONV_DOUBLE_STRAIGHT, board::Orientation::EST);
    gs.plateau.Grille[7][8].ajouterElement(board::TypeCase::CONV_DOUBLE_RIGHT, board::Orientation::SUD);
    engines::MouvementPlateau::activerTapis(ctx, true);
    BOOST_CHECK_EQUAL(gs.joueurs[1].getRobot().getPosition().PosX, 8);
    BOOST_CHECK(gs.joueurs[1].getRobot().getDirection() == board::Orientation::EST);

    gs.plateau.Grille[7][8].ajouterElement(board::TypeCase::GEAR_LEFT, board::Orientation::NORD);
    engines::MouvementPlateau::activerEngrenages(ctx);
    BOOST_CHECK(gs.joueurs[1].getRobot().getDirection() == board::Orientation::NORD);

    gs.phaseCourante = 1;
    gs.plateau.Grille[7][8].ajouterElement(board::TypeCase::PUSHER_ODD, board::Orientation::SUD);
    engines::MouvementPlateau::activerRepoussoirs(ctx);
    BOOST_CHECK_EQUAL(gs.joueurs[1].getRobot().getPosition().PosY, 8);
}

BOOST_AUTO_TEST_CASE(CombatLasersDegatsRespawnEtElimination) {
    state::GameState gs;
    players::PaquetCartes<players::CarteProgramme> paquet;
    paquet.initialiser({{1, players::TypeMouvement::AVANCER_1_CASE, 100, true}});
    std::vector<engines::EvenementJeu> evs;
    engines::ContexteMoteur ctx{gs, paquet, evs};

    // Laser triple sur (1,1) vers l'EST touche J1 en (3,1)
    gs.plateau.Grille[1][1].ajouterElement(board::TypeCase::LASER_TRIPLE, board::Orientation::EST);
    gs.joueurs.push_back(makeJoueur(1, {3, 1}, board::Orientation::OUEST, 2));
    gs.joueurs.push_back(makeJoueur(2, {5, 1}, board::Orientation::NORD, 2));

    engines::CombatEtDegats::executerTirsLasers(ctx);
    BOOST_CHECK_EQUAL(gs.joueurs[0].getTableau().getDegats(), 3); // 3 du laser plateau (J2 bloque par J1)

    // 10 degats detruisent le robot et enlevent 1 vie
    engines::CombatEtDegats::appliquerDegats(ctx, gs.joueurs[0], 7);
    BOOST_CHECK(gs.joueurs[0].getRobot().estDetruit());
    BOOST_CHECK_EQUAL(gs.joueurs[0].getTableau().getVies(), 1);
    BOOST_CHECK_EQUAL(gs.ordreDestructionTour.size(), 1u);

    // Respawn : si archive (3,1) est libre, c'est la seule position valide
    auto posVal = engines::CombatEtDegats::getPositionsRespawnValides(gs, 1);
    BOOST_REQUIRE_EQUAL(posVal.size(), 1u);
    BOOST_CHECK_EQUAL(posVal[0].PosX, 3);

    // Si archive occupee par J2, positions adjacentes valides proposees
    auto r2 = gs.joueurs[1].getRobot();
    r2.setPosition({3, 1});
    gs.joueurs[1].setRobot(r2);
    auto posAdj = engines::CombatEtDegats::getPositionsRespawnValides(gs, 1);
    BOOST_CHECK_GT(posAdj.size(), 1u);
    auto dirs = engines::CombatEtDegats::getDirectionsRespawnValides(gs, 1, posAdj[0]);
    BOOST_CHECK(!dirs.empty());

    // Elimination de J1 => J2 gagne
    auto t1 = gs.joueurs[0].getTableau();
    t1.perdreUneVie();
    gs.joueurs[0].setTableau(t1);
    engines::CombatEtDegats::verifierFinPartieParElimination(gs);
    BOOST_CHECK(gs.etatTour == state::EtatTour::PARTIE_TERMINEE);
    BOOST_CHECK_EQUAL(gs.idGagnant, 2);
}

BOOST_AUTO_TEST_CASE(GameEngineTourCompletHorsTensionEtDrapeaux) {
    board::Plateau plateau;
    // Drapeau 1 juste devant le robot en (0, 10)
    std::vector<board::Drapeau> drapeaux{{1, {0, 10}}, {2, {5, 5}}};
    std::vector<players::Joueur> joueurs{
        makeJoueur(1, {0, 11}, board::Orientation::NORD, 3),
        makeJoueur(2, {1, 11}, board::Orientation::NORD, 3)
    };

    engines::GameEngine engine(plateau, drapeaux, joueurs);
    engine.demarrerNouveauTour();
    BOOST_REQUIRE(engine.getGameState().etatTour == state::EtatTour::PROGRAMMATION);
    BOOST_CHECK(engine.estEnAttenteActionJoueur());

    // Soumissions invalides puis valides
    BOOST_CHECK(!engine.soumettreProgrammation(1, {0, 0, 1, 2, 3}));   // doublon
    BOOST_CHECK(!engine.soumettreProgrammation(1, {99, 1, 2, 3, 4}));  // hors bornes
    BOOST_CHECK(engine.soumettreProgrammation(1, {0, 1, 2, 3, 4}));
    engine.completerProgrammationAleatoire(2);
    BOOST_CHECK(!engine.estEnAttenteActionJoueur());

    // Passage en DECLARATION_HORS_TENSION
    engine.executerEtapeSuivante();
    BOOST_REQUIRE(engine.getGameState().etatTour == state::EtatTour::DECLARATION_HORS_TENSION);
    BOOST_CHECK(engine.declarerHorsTension(1, true));
    BOOST_CHECK(engine.declarerHorsTension(2, false));

    // Execution des 5 phases
    int garde = 0;
    while (engine.getGameState().etatTour != state::EtatTour::PREPARATION_FIN_TOUR &&
           engine.getGameState().etatTour != state::EtatTour::PARTIE_TERMINEE &&
           garde++ < 40) {
        engine.executerEtapeSuivante();
    }
    BOOST_CHECK(!engine.getEvenements().empty());
    auto vue = engine.getVuePourJoueur(1);
    BOOST_CHECK_EQUAL(vue.joueurs.size(), 2u);
    engine.viderEvenements();
    BOOST_CHECK(engine.getEvenements().empty());

    // Nouveau tour : J1 passe Hors Tension puis repond au maintien au tour suivant
    if (engine.getGameState().etatTour == state::EtatTour::PREPARATION_FIN_TOUR) {
        engine.executerEtapeSuivante(); // demarrerNouveauTour -> J1 devient horsTensionActif
    }
}

BOOST_AUTO_TEST_CASE(GameEngineLoadJson) {
    const std::string tmpValid = "test_save_valid.json";
    const std::string tmpBad   = "test_save_bad.json";
    {
        std::ofstream f1(tmpValid);
        f1 << R"({"nb_joueurs": 3, "plateau": "Test", "orientation_plateau": 1, "docking_bay": "DB1"})";
        std::ofstream f2(tmpBad);
        f2 << "{ json casse";
    }

    engines::GameEngine engine(state::GameState{});
    BOOST_CHECK(!engine.load(file::path("n_existe_pas.json")));
    BOOST_CHECK(!engine.load(file::path(tmpBad)));
    BOOST_CHECK(engine.load(file::path(tmpValid)));
    BOOST_CHECK_EQUAL(engine.getGameState().joueurs.size(), 3u);

    std::remove(tmpValid.c_str());
    std::remove(tmpBad.c_str());
}

BOOST_AUTO_TEST_SUITE_END()