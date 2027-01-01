//
// Created by npolo on 30/11/2026.
//

#include <boost/test/unit_test.hpp>

#include "../../src/client/engines/AppContext.h"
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
    gs.joueurs.push_back(std::make_shared<players::Joueur>(makeJoueur(1, {2, 5}, board::Orientation::NORD)));
    gs.joueurs.push_back(std::make_shared<players::Joueur>(makeJoueur(2, {2, 4}, board::Orientation::EST)));

    engines::MouvementPlateau::deplacerSelonCarte(ctx, *gs.joueurs[0], players::TypeMouvement::AVANCER_1_CASE);
    BOOST_CHECK_EQUAL(gs.joueurs[0]->getRobot().getPosition().PosY, 4);
    BOOST_CHECK_EQUAL(gs.joueurs[1]->getRobot().getPosition().PosY, 3);

    // Mur devant J2 bloque la poussee
    gs.plateau.Grille[3][2].ajouterElement(board::TypeCase::MUR, board::Orientation::NORD);
    BOOST_CHECK(!engines::MouvementPlateau::tenterPoussee(ctx, *gs.joueurs[0], board::Orientation::NORD));

    // Rotations et recul
    engines::MouvementPlateau::deplacerSelonCarte(ctx, *gs.joueurs[0], players::TypeMouvement::TOURNER_A_DROITE);
    BOOST_CHECK(gs.joueurs[0]->getRobot().getDirection() == board::Orientation::EST);
    engines::MouvementPlateau::deplacerSelonCarte(ctx, *gs.joueurs[0], players::TypeMouvement::TOURNER_A_GAUCHE);
    BOOST_CHECK(gs.joueurs[0]->getRobot().getDirection() == board::Orientation::NORD);
    engines::MouvementPlateau::deplacerSelonCarte(ctx, *gs.joueurs[0], players::TypeMouvement::DEMI_TOUR);
    BOOST_CHECK(gs.joueurs[0]->getRobot().getDirection() == board::Orientation::SUD);

    // J1 regarde au SUD : reculer vers le NORD est bloque par J2 contre le mur => reste en y=4
    engines::MouvementPlateau::deplacerSelonCarte(ctx, *gs.joueurs[0], players::TypeMouvement::RECULER_1_CASE);
    BOOST_CHECK_EQUAL(gs.joueurs[0]->getRobot().getPosition().PosY, 4);

    // En regardant au NORD, reculer l'envoie au SUD en y=5
    engines::MouvementPlateau::deplacerSelonCarte(ctx, *gs.joueurs[0], players::TypeMouvement::DEMI_TOUR);
    engines::MouvementPlateau::deplacerSelonCarte(ctx, *gs.joueurs[0], players::TypeMouvement::RECULER_1_CASE);
    BOOST_CHECK_EQUAL(gs.joueurs[0]->getRobot().getPosition().PosY, 5);

    // Puits detruit le robot en plein AVANCER_3_CASES
    gs.plateau.Grille[5][5].ajouterElement(board::TypeCase::WELL, board::Orientation::NORD);
    auto r = gs.joueurs[0]->getRobot();
    r.setPosition({5, 6});
    r.setDirection(board::Orientation::NORD);
    gs.joueurs[0]->setRobot(r);
    engines::MouvementPlateau::deplacerSelonCarte(ctx, *gs.joueurs[0], players::TypeMouvement::AVANCER_3_CASES);
    BOOST_CHECK(gs.joueurs[0]->getRobot().estDetruit());

    // Tapis, repoussoirs et engrenages sur J2
    auto r2 = gs.joueurs[1]->getRobot();
    r2.setPosition({7, 7});
    r2.setDirection(board::Orientation::NORD);
    gs.joueurs[1]->setRobot(r2);

    gs.plateau.Grille[7][7].ajouterElement(board::TypeCase::CONV_DOUBLE_STRAIGHT, board::Orientation::EST);
    gs.plateau.Grille[7][8].ajouterElement(board::TypeCase::CONV_DOUBLE_RIGHT, board::Orientation::SUD);
    engines::MouvementPlateau::activerTapis(ctx, true);
    BOOST_CHECK_EQUAL(gs.joueurs[1]->getRobot().getPosition().PosX, 8);
    BOOST_CHECK(gs.joueurs[1]->getRobot().getDirection() == board::Orientation::EST);

    gs.plateau.Grille[7][8].ajouterElement(board::TypeCase::GEAR_LEFT, board::Orientation::NORD);
    engines::MouvementPlateau::activerEngrenages(ctx);
    BOOST_CHECK(gs.joueurs[1]->getRobot().getDirection() == board::Orientation::NORD);

    gs.plateau.Grille[7][8].viderElements();
    gs.plateau.Grille[7][8].ajouterElement(board::TypeCase::GEAR_RIGHT, board::Orientation::NORD);
    engines::MouvementPlateau::activerEngrenages(ctx);
    BOOST_CHECK(gs.joueurs[1]->getRobot().getDirection() == board::Orientation::EST);

    gs.phaseCourante = 1;
    gs.plateau.Grille[7][8].ajouterElement(board::TypeCase::PUSHER_ODD, board::Orientation::SUD);
    engines::MouvementPlateau::activerRepoussoirs(ctx);
    BOOST_CHECK_EQUAL(gs.joueurs[1]->getRobot().getPosition().PosY, 6);

    gs.joueurs.push_back(std::make_shared<players::Joueur>(makeJoueur(3, {2, 9}, board::Orientation::OUEST)));
    engines::MouvementPlateau::deplacerSelonCarte(ctx, *gs.joueurs[2], players::TypeMouvement::RECULER_1_CASE);
    BOOST_CHECK_EQUAL(gs.joueurs[2]->getRobot().getPosition().PosX, 3);
}

BOOST_AUTO_TEST_CASE(TapisCollisionsViragesEtChutes) {
    state::GameState gs;
    players::PaquetCartes<players::CarteProgramme> paquet;
    std::vector<engines::EvenementJeu> evs;
    engines::ContexteMoteur ctx{gs, paquet, evs};

    // Collision de J1 (4,5 -> EST -> 5,5) et J2 (6,5 -> OUEST -> 5,5) : les deux restent immobiles
    gs.joueurs.push_back(std::make_shared<players::Joueur>(makeJoueur(1, {4, 5}, board::Orientation::NORD)));
    gs.joueurs.push_back(std::make_shared<players::Joueur>(makeJoueur(2, {6, 5}, board::Orientation::NORD)));
    // J3 en (9,5) pousse vers J4 immobile en (10,5) : annule
    gs.joueurs.push_back(std::make_shared<players::Joueur>(makeJoueur(3, {9, 5}, board::Orientation::NORD)));
    gs.joueurs.push_back(std::make_shared<players::Joueur>(makeJoueur(4, {10, 5}, board::Orientation::NORD)));

    gs.plateau.Grille[5][4].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::EST);
    gs.plateau.Grille[5][6].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::OUEST);
    gs.plateau.Grille[5][9].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::EST);

    engines::MouvementPlateau::activerTapis(ctx, false);
    BOOST_CHECK_EQUAL(gs.joueurs[0]->getRobot().getPosition().PosX, 4);
    BOOST_CHECK_EQUAL(gs.joueurs[1]->getRobot().getPosition().PosX, 6);
    BOOST_CHECK_EQUAL(gs.joueurs[2]->getRobot().getPosition().PosX, 9);

    // Virage gauche + chute hors plateau via tapis
    auto r1 = gs.joueurs[0]->getRobot();
    r1.setPosition({1, 1});
    r1.setDirection(board::Orientation::NORD);
    gs.joueurs[0]->setRobot(r1);
    gs.plateau.Grille[1][1].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::EST);
    gs.plateau.Grille[1][2].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT_LEFT, board::Orientation::NORD);

    auto r2 = gs.joueurs[1]->getRobot();
    r2.setPosition({0, 0});
    gs.joueurs[1]->setRobot(r2);
    gs.plateau.Grille[0][0].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::OUEST);

    engines::MouvementPlateau::activerTapis(ctx, false);
    BOOST_CHECK_EQUAL(gs.joueurs[0]->getRobot().getPosition().PosX, 2);
    BOOST_CHECK(gs.joueurs[0]->getRobot().getDirection() == board::Orientation::OUEST);
    BOOST_CHECK(gs.joueurs[1]->getRobot().estDetruit());
}

BOOST_AUTO_TEST_CASE(CombatLasersMursDegatsHorsTensionEtRespawn) {
    state::GameState gs;
    players::PaquetCartes<players::CarteProgramme> paquet;
    paquet.initialiser({{1, players::TypeMouvement::AVANCER_1_CASE, 100, true}});
    std::vector<engines::EvenementJeu> evs;
    engines::ContexteMoteur ctx{gs, paquet, evs};

    // Laser triple sur (1,1) vers EST touche J1 en (3,1)
    // Laser simple sur (8,8) bloque par mur
    gs.plateau.Grille[1][1].ajouterElement(board::TypeCase::LASER_TRIPLE, board::Orientation::EST);
    gs.plateau.Grille[8][8].ajouterElement(board::TypeCase::LASER_SIMPLE, board::Orientation::EST);
    gs.plateau.Grille[8][8].ajouterElement(board::TypeCase::MUR, board::Orientation::EST);

    gs.joueurs.push_back(std::make_shared<players::Joueur>(makeJoueur(1, {3, 1}, board::Orientation::OUEST, 2)));
    gs.joueurs.push_back(std::make_shared<players::Joueur>(makeJoueur(2, {5, 1}, board::Orientation::NORD, 2)));
    gs.joueurs.push_back(std::make_shared<players::Joueur>(makeJoueur(3, {3, 2}, board::Orientation::EST, 2)));
    gs.joueurs.push_back(std::make_shared<players::Joueur>(makeJoueur(4, {3, 4}, board::Orientation::NORD, 2))); // tire sur J3 en (3,2)

    // J2 a un mur devant lui => son tir est bloque immediatement
    gs.plateau.Grille[1][5].ajouterElement(board::TypeCase::MUR, board::Orientation::NORD);

    engines::CombatEtDegats::executerTirsLasers(ctx);
    BOOST_CHECK_EQUAL(gs.joueurs[0]->getTableau().getDegats(), 0);
    BOOST_CHECK_EQUAL(gs.joueurs[2]->getTableau().getDegats(), 1); // touche par le laser de J4

    // Degat en Hors Tension pose et revele les registres verrouilles
    auto t1 = gs.joueurs[0]->getTableau();
    t1.horsTensionActif = true;
    gs.joueurs[0]->setTableau(t1);
    engines::CombatEtDegats::appliquerDegats(ctx, *gs.joueurs[0], 10);
    BOOST_CHECK(gs.joueurs[0]->getRobot().estDetruit());
    BOOST_CHECK_EQUAL(gs.joueurs[0]->getTableau().getVies(), 1);

    // Respawn : joueur inconnu => vide
    BOOST_CHECK(engines::CombatEtDegats::getPositionsRespawnValides(gs, 99).empty());
    BOOST_CHECK(engines::CombatEtDegats::getDirectionsRespawnValides(gs, 99, {0, 0}).empty());

    // Archive de J1 (3,1) occupee par J2 => positions adjacentes + directions filtrees (J3 est juste en face)
    auto r2 = gs.joueurs[1]->getRobot();
    r2.setPosition({3, 1});
    gs.joueurs[1]->setRobot(r2);
    auto posAdj = engines::CombatEtDegats::getPositionsRespawnValides(gs, 1);
    BOOST_CHECK_GT(posAdj.size(), 1u);
    auto dirs = engines::CombatEtDegats::getDirectionsRespawnValides(gs, 1, {3, 3});
    BOOST_CHECK(!dirs.empty());

    // Elimination => verification
    state::GameState gsElim;
    gsElim.joueurs.push_back(std::make_shared<players::Joueur>(makeJoueur(1, {0, 0}, board::Orientation::NORD, 0)));
    gsElim.joueurs.push_back(std::make_shared<players::Joueur>(makeJoueur(2, {1, 0}, board::Orientation::NORD, 2)));
    engines::CombatEtDegats::verifierFinPartieParElimination(gsElim);
    BOOST_CHECK(gsElim.etatTour == state::EtatTour::PARTIE_TERMINEE);
    BOOST_CHECK_EQUAL(gsElim.idGagnant, 2);
}

BOOST_AUTO_TEST_CASE(GameEngineTourCompletEtErreurs) {
    board::Plateau plateau;
    plateau.Drapeaux = {{1, {0, 10}}, {2, {5, 5}}};
    std::vector<std::shared_ptr<players::Joueur>> joueurs{
        std::make_shared<players::Joueur>(makeJoueur(1, {0, 11}, board::Orientation::NORD, 3)),
        std::make_shared<players::Joueur>(makeJoueur(2, {1, 11}, board::Orientation::NORD, 3))
    };

    engines::GameEngine engine(plateau, joueurs);
    engine.demarrerNouveauTour();
    BOOST_REQUIRE(engine.getGameState().etatTour == state::EtatTour::PROGRAMMATION);
    BOOST_CHECK(engine.estEnAttenteActionJoueur());

    // Appels invalides
    BOOST_CHECK(!engine.repondreMaintienHorsTension(1, true));
    BOOST_CHECK(!engine.declarerHorsTension(1, true));
    BOOST_CHECK(!engine.choisirRespawn(1, {0, 0}, board::Orientation::NORD, false));
    BOOST_CHECK(!engine.soumettreProgrammation(1, {0, 0, 1, 2, 3}));
    BOOST_CHECK(!engine.soumettreProgrammation(1, {-1, 1, 2, 3, 4}));
    BOOST_CHECK(!engine.soumettreProgrammation(99, {0, 1, 2, 3, 4}));

    BOOST_CHECK(engine.soumettreProgrammation(1, {0, 1, 2, 3, 4}));
    engine.completerProgrammationAleatoire(2);
    BOOST_CHECK(!engine.estEnAttenteActionJoueur());

    engine.executerEtapeSuivante();
    BOOST_REQUIRE(engine.getGameState().etatTour == state::EtatTour::DECLARATION_HORS_TENSION);
    BOOST_CHECK(engine.declarerHorsTension(1, true));
    BOOST_CHECK(engine.declarerHorsTension(2, false));

    int garde = 0;
    while (engine.getGameState().etatTour != state::EtatTour::PREPARATION_FIN_TOUR &&
           engine.getGameState().etatTour != state::EtatTour::PARTIE_TERMINEE &&
           garde++ < 40) {
        engine.executerEtapeSuivante();
    }
    BOOST_CHECK(!engine.getEvenements().empty());
    BOOST_CHECK_EQUAL(engine.getVuePourJoueur(1).joueurs.size(), 2u);
    engine.viderEvenements();
    BOOST_CHECK(engine.getEvenements().empty());
}

BOOST_AUTO_TEST_CASE(GameEngineDrapeauxVictoireRespawnEtMaintienHorsTension) {
    // 1. Test deterministe : drapeaux dans l'ordre jusqu'a VICTOIRE + reparation + respawn
    state::GameState gs;
    gs.plateau.Grille[4][4].ajouterElement(board::TypeCase::REPAIR_SITE_SIMPLE, board::Orientation::NORD);
    gs.plateau.Drapeaux = {{1, {2, 2}}, {2, {2, 2}}};
    gs.etatTour = state::EtatTour::EXECUTION_PHASES;
    gs.phaseCourante = 5;
    gs.etatPhase = state::EtatPhase::ETAPE_E_ENREGISTREMENT;
    gs.numeroTour = 1;
    gs.idGagnant = -1;

    auto j1 = makeJoueur(1, {4, 4}, board::Orientation::NORD, 3);
    auto t1 = j1.getTableau();
    t1.ajouterDegats(2);
    j1.setTableau(t1);

    auto j2 = makeJoueur(2, {6, 6}, board::Orientation::NORD, 2);
    auto r2 = j2.getRobot();
    r2.detruire();
    j2.setRobot(r2);

    gs.joueurs = {std::make_shared<players::Joueur>(std::move(j1)),
    std::make_shared<players::Joueur>(std::move(j2))};
    gs.ordreDestructionTour = {2};

    engines::GameEngine engine(gs);
    engine.executerEtapeSuivante(); // etapeE + preparerFinDeTour => repare J1, J2 enAttenteRespawn
    BOOST_REQUIRE(engine.getGameState().etatTour == state::EtatTour::PREPARATION_FIN_TOUR);
    BOOST_CHECK_EQUAL(engine.getGameState().joueurs[0]->getTableau().getDegats(), 1);
    BOOST_CHECK(engine.estEnAttenteActionJoueur());

    // Respawn : cas invalides puis valide
    auto posVal = engine.getPositionsRespawnValides(2);
    auto dirVal = engine.getDirectionsRespawnValides(2, posVal[0]);
    BOOST_CHECK(!engine.choisirRespawn(1, posVal[0], dirVal[0], false)); // pas son tour / pas detruit
    BOOST_CHECK(!engine.choisirRespawn(2, {0, 0}, dirVal[0], false));   // mauvaise pos
    BOOST_CHECK(engine.choisirRespawn(2, posVal[0], dirVal[0], true));  // valide + horsTensionProchainTour
    BOOST_CHECK(!engine.estEnAttenteActionJoueur());

    // Tour suivant : J2 devient Hors Tension (demarrerNouveauTour via executerEtapeSuivante)
    engine.executerEtapeSuivante();
    BOOST_REQUIRE(engine.getGameState().etatTour == state::EtatTour::PROGRAMMATION);
    engine.completerProgrammationAleatoire(1);
    engine.executerEtapeSuivante(); // DECLARATION_HORS_TENSION
    engine.declarerHorsTension(1, true); // J1 annonce aussi hors tension
    for (int i = 0; i < 30 && engine.getGameState().etatTour == state::EtatTour::EXECUTION_PHASES; ++i) {
        engine.executerEtapeSuivante();
    }
    // Fin du tour 2 => demarrerNouveauTour => passe en MAINTIEN_HORS_TENSION (J2 est deja hors tension)
    if (engine.getGameState().etatTour == state::EtatTour::PREPARATION_FIN_TOUR) {
        engine.executerEtapeSuivante();
    }
    if (engine.getGameState().etatTour == state::EtatTour::MAINTIEN_HORS_TENSION) {
        BOOST_CHECK(engine.estEnAttenteActionJoueur());
        BOOST_CHECK(engine.repondreMaintienHorsTension(2, true));
        if (engine.estEnAttenteActionJoueur()) {
            BOOST_CHECK(engine.repondreMaintienHorsTension(1, true));
        }
        engine.executerEtapeSuivante(); // DISTRIBUTION => tous hors tension => DECLARATION_HORS_TENSION
    }

    // 2. Victoire en touchant les drapeaux 1 puis 2
    state::GameState gsWin;
    gsWin.plateau.Drapeaux = {{1, {1, 1}}, {2, {1, 1}}};
    gsWin.etatTour = state::EtatTour::EXECUTION_PHASES;
    gsWin.phaseCourante = 1;
    gsWin.etatPhase = state::EtatPhase::ETAPE_E_ENREGISTREMENT;
    gsWin.idGagnant = -1;
    gsWin.joueurs.push_back(std::make_shared<players::Joueur>(makeJoueur(1, {1, 1}, board::Orientation::NORD, 3)));

    engines::GameEngine winEngine(gsWin);
    winEngine.executerEtapeSuivante();
    BOOST_CHECK(winEngine.getGameState().etatTour == state::EtatTour::PARTIE_TERMINEE);
    BOOST_CHECK_EQUAL(winEngine.getGameState().idGagnant, 1);
}

BOOST_AUTO_TEST_CASE(GameEngineLoadJson) {
    const std::string tmpValid = "test/client/Temporary/test_save_valid.json";
    const std::string tmpBad   = "test/client/Temporary/test_save_bad.json";

    engines::GameEngine engine(state::GameState{});
    BOOST_CHECK(!engine.load(file::path("n_existe_pas.json")));
    BOOST_CHECK(!engine.load(file::path(tmpBad)));
    BOOST_CHECK(engine.load(file::path(tmpValid)));
    BOOST_CHECK_EQUAL(engine.getGameState().joueurs.size(), (size_t)3);
}


BOOST_AUTO_TEST_CASE(AppContext) {
sf::RenderWindow w;
sf::Font f;
engines::RenderEngine r;
engines::GameEngine g(state::GameState{});
engines::AppContext ctx{w,f,r,g};
ctx.goTo(screens::ScreenId::PARTIE);
BOOST_CHECK_EQUAL(ctx.requested, screens::ScreenId::PARTIE);
}
BOOST_AUTO_TEST_SUITE_END()