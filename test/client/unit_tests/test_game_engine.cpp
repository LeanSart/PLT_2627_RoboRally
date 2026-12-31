#include <boost/test/unit_test.hpp>

#include "../../../src/client/engines/GameEngine.h"
#include "../../../src/client/engines/EvenementJeu.h"
#include "../../../src/client/engines/TypeEvenement.h"
#include "../../../src/client/state/GameState.h"
#include "../../../src/client/state/EtatTour.h"
#include "../../../src/client/state/EtatPhase.h"
#include "../../../src/client/players/Joueur.h"
#include "../../../src/client/players/TableauDeBord.h"
#include "../../../src/client/players/CarteProgramme.h"
#include "../../../src/client/players/TypeMouvement.h"
#include "../../../src/client/board/Plateau.h"
#include "../../../src/client/board/Robot.h"
#include "../../../src/client/board/Position.h"
#include "../../../src/client/board/Orientation.h"
#include "../../../src/client/board/TypeCase.h"
#include "../../../src/client/file/path.h"

#include <array>
#include <cstdio>
#include <fstream>
#include <memory>
#include <set>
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

int compterEvenements(const std::vector<engines::EvenementJeu>& evs, engines::TypeEvenement type) {
    int count = 0;
    for (const auto& e : evs) {
        if (e.type == type) ++count;
    }
    return count;
}

struct TempFileGuard {
    std::string path;
    explicit TempFileGuard(std::string p) : path(std::move(p)) {}
    ~TempFileGuard() {
        std::remove(path.c_str());
        std::remove((path + ".tmp").c_str());
    }
};

} // namespace

BOOST_AUTO_TEST_SUITE(GameEngineUnitSuite)

BOOST_AUTO_TEST_CASE(ConstructeurPlateauEtPlacementQuaisDepart) {
    board::Plateau plateau;
    plateau.loadPlateau(
        "assets/boards/Maelstrom.json",
        board::Orientation::NORD,
        "assets/boards/Docking_Bay_1.json"
    );

    // J1 en quai 1 (5,14), J2 en quai 2 (6,14), J99 sans quai correspondant
    auto j1 = makeJoueur(1, {0, 0}, board::Orientation::SUD, 1);
    auto j2 = makeJoueur(2, {0, 0}, board::Orientation::EST, 2);
    auto jSansQuai = makeJoueur(3, {4, 4}, board::Orientation::OUEST, 3);
    jSansQuai->setQuaiDepart(99);

    engines::GameEngine engine(plateau, {j1, j2, jSansQuai});
    const auto& gs = engine.getGameState();

    BOOST_CHECK(gs.etatTour == state::EtatTour::DISTRIBUTION);
    BOOST_CHECK(gs.etatPhase == state::EtatPhase::ETAPE_A_REVELATION);
    BOOST_CHECK_EQUAL(gs.numeroTour, 1);
    BOOST_CHECK_EQUAL(gs.phaseCourante, 1);
    BOOST_CHECK_EQUAL(gs.idGagnant, -1);
    BOOST_REQUIRE_EQUAL(gs.joueurs.size(), 3u);

    // Constructeur reinitialise les tableaux de bord a 3 vies / 0 degat
    for (const auto& j : gs.joueurs) {
        BOOST_CHECK_EQUAL(j->getTableau().getVies(), 3);
        BOOST_CHECK_EQUAL(j->getTableau().getDegats(), 0);
    }

    // Placement sur les quais 1 et 2
    BOOST_CHECK_EQUAL(gs.joueurs[0]->getRobot().getPosition().PosX, 5);
    BOOST_CHECK_EQUAL(gs.joueurs[0]->getRobot().getPosition().PosY, 14);
    BOOST_CHECK_EQUAL(gs.joueurs[0]->getRobot().getDirection(), board::Orientation::NORD);
    BOOST_CHECK_EQUAL(gs.joueurs[1]->getRobot().getPosition().PosX, 6);
    BOOST_CHECK_EQUAL(gs.joueurs[1]->getRobot().getPosition().PosY, 14);
    BOOST_CHECK_EQUAL(gs.joueurs[1]->getRobot().getDirection(), board::Orientation::NORD);

    // Sans quai : conserve sa position initiale
    BOOST_CHECK_EQUAL(gs.joueurs[2]->getRobot().getPosition().PosX, 4);
    BOOST_CHECK_EQUAL(gs.joueurs[2]->getRobot().getPosition().PosY, 4);
}

BOOST_AUTO_TEST_CASE(DistributionPaquetParDefaut84CartesUniques) {
    // Avec 10 joueurs actifs x 9 cartes = 90 > 84 : les 84 premieres cartes
    // distribuees proviennent toutes du paquet par defaut et sont uniques.
    board::Plateau plateau;
    std::vector<std::shared_ptr<players::Joueur>> joueurs;
    for (int i = 1; i <= 10; ++i) {
        joueurs.push_back(makeJoueur(i, {i - 1, 0}, board::Orientation::NORD));
    }

    engines::GameEngine engine(plateau, joueurs);
    engine.demarrerNouveauTour();
    BOOST_REQUIRE(engine.getGameState().etatTour == state::EtatTour::PROGRAMMATION);

    std::set<int> idsVus;
    std::vector<players::CarteProgramme> toutes;
    for (int i = 0; i < 9; ++i) {
        const auto mainJ = engine.getGameState().joueurs[i]->getMain();
        BOOST_REQUIRE_EQUAL(mainJ.size(), 9u);
        for (const auto& c : mainJ) {
            BOOST_CHECK_GE(c.id, 1);
            BOOST_CHECK_LE(c.id, 84);
            BOOST_CHECK(c.estCachee);
            idsVus.insert(c.id);
            toutes.push_back(c);
        }
    }
    // 9 * 9 = 81 cartes uniques piochees avant recyclage
    BOOST_CHECK_EQUAL(idsVus.size(), 81u);

    // Le 10e joueur recoit les 3 dernieres + 6 cartes (paquet vide car non defaussees)
    const auto main10 = engine.getGameState().joueurs[9]->getMain();
    BOOST_REQUIRE_EQUAL(main10.size(), 9u);
    int cartesValides10 = 0;
    for (const auto& c : main10) {
        if (c.id > 0) {
            BOOST_CHECK(idsVus.insert(c.id).second);
            ++cartesValides10;
        }
    }
    BOOST_CHECK_EQUAL(cartesValides10, 3);
    BOOST_CHECK_EQUAL(idsVus.size(), 84u);
}

BOOST_AUTO_TEST_CASE(DistributionProportionnelleAuxDegatsEtRecyclage) {
    state::GameState gs;
    gs.etatTour = state::EtatTour::DISTRIBUTION;
    gs.numeroTour = 1;
    gs.phaseCourante = 1;
    gs.idGagnant = -1;

    auto j0 = makeJoueur(1, {0, 0}, board::Orientation::NORD); // 0 degat -> 9 cartes
    auto j3 = makeJoueur(2, {1, 0}, board::Orientation::NORD); // 3 degats -> 6 cartes
    auto t3 = j3->getTableau();
    t3.setDegats(3);
    j3->setTableau(t3);

    auto j5 = makeJoueur(3, {2, 0}, board::Orientation::NORD); // 5 degats -> 4 cartes
    auto t5 = j5->getTableau();
    t5.setDegats(5);
    j5->setTableau(t5);

    auto j9 = makeJoueur(4, {3, 0}, board::Orientation::NORD); // 9 degats -> 0 carte
    auto t9 = j9->getTableau();
    t9.setDegats(9);
    j9->setTableau(t9);

    auto jElim = makeJoueur(5, {4, 0}, board::Orientation::NORD, 0); // elimine -> 0 carte
    gs.joueurs = {j0, j3, j5, j9, jElim};

    engines::GameEngine engine(gs);
    engine.demarrerNouveauTour();

    BOOST_REQUIRE(engine.getGameState().etatTour == state::EtatTour::PROGRAMMATION);
    BOOST_CHECK_EQUAL(engine.getGameState().joueurs[0]->getMain().size(), 9u);
    BOOST_CHECK_EQUAL(engine.getGameState().joueurs[1]->getMain().size(), 6u);
    BOOST_CHECK_EQUAL(engine.getGameState().joueurs[2]->getMain().size(), 4u);
    BOOST_CHECK_EQUAL(engine.getGameState().joueurs[3]->getMain().size(), 0u);
    BOOST_CHECK_EQUAL(engine.getGameState().joueurs[4]->getMain().size(), 0u);
    BOOST_CHECK(engine.getGameState().joueurs[4]->aValideProgrammation);
    BOOST_CHECK(!engine.getGameState().joueurs[0]->aValideProgrammation);
}

BOOST_AUTO_TEST_CASE(SoumettreProgrammationValidationsEtRegistresVerrouilles) {
    state::GameState gs;
    gs.etatTour = state::EtatTour::DISTRIBUTION;
    gs.numeroTour = 1;
    gs.phaseCourante = 1;
    gs.idGagnant = -1;

    auto j1 = makeJoueur(1, {2, 2}, board::Orientation::NORD);
    // J2 a 6 degats (registres 3 et 4 verrouilles avec cartes deja posees)
    auto j2 = makeJoueur(2, {5, 2}, board::Orientation::NORD);
    auto t2 = j2->getTableau();
    players::CarteProgramme lock3{903, players::TypeMouvement::TOURNER_A_DROITE, 200, true};
    players::CarteProgramme lock4{904, players::TypeMouvement::DEMI_TOUR, 40, true};
    t2.poserCarte(3, lock3);
    t2.poserCarte(4, lock4);
    t2.ajouterDegats(6);
    j2->setTableau(t2);

    auto jElim = makeJoueur(3, {8, 2}, board::Orientation::NORD, 0);
    gs.joueurs = {j1, j2, jElim};

    engines::GameEngine engine(gs);

    // Hors phase PROGRAMMATION : refuse
    BOOST_CHECK(!engine.soumettreProgrammation(1, {0, 1, 2, 3, 4}));
    engine.completerProgrammationAleatoire(1);
    BOOST_CHECK(engine.getGameState().joueurs[0]->getMain().empty());

    engine.demarrerNouveauTour();
    BOOST_REQUIRE(engine.getGameState().etatTour == state::EtatTour::PROGRAMMATION);
    BOOST_CHECK(engine.estEnAttenteActionJoueur());

    // Cas invalides pour J1
    BOOST_CHECK(!engine.soumettreProgrammation(99, {0, 1, 2, 3, 4})); // inconnu
    BOOST_CHECK(!engine.soumettreProgrammation(3, {0, 1, 2, 3, 4}));  // elimine
    BOOST_CHECK(!engine.soumettreProgrammation(1, {-1, 1, 2, 3, 4})); // indice negatif
    BOOST_CHECK(!engine.soumettreProgrammation(1, {0, 9, 2, 3, 4}));  // hors bornes
    BOOST_CHECK(!engine.soumettreProgrammation(1, {2, 2, 0, 1, 3}));  // doublon

    // Soumission valide dans un ordre personnalise pour J1
    const auto main1 = engine.getGameState().joueurs[0]->getMain();
    BOOST_REQUIRE_EQUAL(main1.size(), 9u);
    const std::array<int, 5> choix1 = {8, 0, 5, 2, 7};
    BOOST_CHECK(engine.soumettreProgrammation(1, choix1));

    const auto& j1Apres = *engine.getGameState().joueurs[0];
    BOOST_CHECK(j1Apres.aValideProgrammation);
    BOOST_CHECK(j1Apres.getMain().empty());
    for (int phase = 0; phase < 5; ++phase) {
        const auto reg = j1Apres.getTableau().getRegistre(phase);
        BOOST_REQUIRE(reg.has_value());
        BOOST_CHECK_EQUAL(reg->id, main1[choix1[phase]].id);
        BOOST_CHECK(reg->estCachee);
        BOOST_CHECK(!j1Apres.getTableau().estRevele(phase));
    }

    // Re-soumission interdite une fois valide
    BOOST_CHECK(!engine.soumettreProgrammation(1, {0, 1, 2, 3, 4}));

    // J2 a les registres 3 et 4 verrouilles : seuls les indices 0..2 comptent
    // Les valeurs aux emplacements 3 et 4 (meme -1 ou doublons) sont ignorees
    const auto main2 = engine.getGameState().joueurs[1]->getMain();
    BOOST_REQUIRE_EQUAL(main2.size(), 3u);
    BOOST_CHECK(engine.soumettreProgrammation(2, {2, 0, 1, -1, 0}));

    const auto& j2Apres = *engine.getGameState().joueurs[1];
    BOOST_CHECK(j2Apres.aValideProgrammation);
    BOOST_CHECK(j2Apres.getMain().empty());
    BOOST_CHECK_EQUAL(j2Apres.getTableau().getRegistre(0)->id, main2[2].id);
    BOOST_CHECK_EQUAL(j2Apres.getTableau().getRegistre(1)->id, main2[0].id);
    BOOST_CHECK_EQUAL(j2Apres.getTableau().getRegistre(2)->id, main2[1].id);
    // Registres verrouilles preserves intacts et toujours reveles
    BOOST_CHECK_EQUAL(j2Apres.getTableau().getRegistre(3)->id, 903);
    BOOST_CHECK(j2Apres.getTableau().estRevele(3));
    BOOST_CHECK_EQUAL(j2Apres.getTableau().getRegistre(4)->id, 904);
    BOOST_CHECK(j2Apres.getTableau().estRevele(4));

    BOOST_CHECK(!engine.estEnAttenteActionJoueur());
}

BOOST_AUTO_TEST_CASE(CompleterProgrammationAleatoireEtVerrous) {
    state::GameState gs;
    gs.etatTour = state::EtatTour::DISTRIBUTION;
    gs.numeroTour = 1;
    gs.phaseCourante = 1;
    gs.idGagnant = -1;

    auto j1 = makeJoueur(1, {1, 1}, board::Orientation::NORD);
    auto t1 = j1->getTableau();
    t1.poserCarte(4, {777, players::TypeMouvement::DEMI_TOUR, 20, true});
    t1.ajouterDegats(5); // registre 4 verrouille
    j1->setTableau(t1);
    gs.joueurs = {j1};

    engines::GameEngine engine(gs);
    engine.demarrerNouveauTour();
    const auto main1 = engine.getGameState().joueurs[0]->getMain();
    BOOST_REQUIRE_EQUAL(main1.size(), 4u);

    // Joueur inconnu : sans effet
    engine.completerProgrammationAleatoire(99);
    BOOST_CHECK(engine.estEnAttenteActionJoueur());

    engine.completerProgrammationAleatoire(1);
    BOOST_CHECK(!engine.estEnAttenteActionJoueur());
    const auto& j1Apres = *engine.getGameState().joueurs[0];
    BOOST_CHECK(j1Apres.aValideProgrammation);
    BOOST_CHECK(j1Apres.getMain().empty());
    for (int i = 0; i < 4; ++i) {
        BOOST_CHECK_EQUAL(j1Apres.getTableau().getRegistre(i)->id, main1[i].id);
        BOOST_CHECK(j1Apres.getTableau().getRegistre(i)->estCachee);
    }
    BOOST_CHECK_EQUAL(j1Apres.getTableau().getRegistre(4)->id, 777);
    BOOST_CHECK(j1Apres.getTableau().estRevele(4));
}

BOOST_AUTO_TEST_CASE(ExecutionPhaseRevelationOrdreVitesseEtEffacementFinTour) {
    state::GameState gs;
    gs.etatTour = state::EtatTour::EXECUTION_PHASES;
    gs.etatPhase = state::EtatPhase::ETAPE_A_REVELATION;
    gs.numeroTour = 1;
    gs.phaseCourante = 1;
    gs.idGagnant = -1;

    // J1 plus lent (300) pousse EST vers J2 ; J2 plus rapide (800) s'avance d'abord vers NORD
    // Si l'ordre de vitesse est respecte, J2 quitte (5,5) avant l'arrivee de J1 -> J1 finit en (5,5) sans pousser J2 !
    auto j1 = makeJoueur(1, {4, 5}, board::Orientation::EST);
    auto t1 = j1->getTableau();
    t1.poserCarte(0, {1, players::TypeMouvement::AVANCER_1_CASE, 300, true});
    j1->setTableau(t1);

    auto j2 = makeJoueur(2, {5, 5}, board::Orientation::NORD);
    auto t2 = j2->getTableau();
    t2.poserCarte(0, {2, players::TypeMouvement::AVANCER_1_CASE, 800, true});
    j2->setTableau(t2);

    gs.joueurs = {j1, j2};
    engines::GameEngine engine(gs);

    // Etape A : revelation des registres de la phase 1
    engine.executerEtapeSuivante();
    BOOST_CHECK(engine.getGameState().etatPhase == state::EtatPhase::ETAPE_B_DEPLACEMENT_ROBOTS);
    BOOST_CHECK(engine.getGameState().joueurs[0]->getTableau().estRevele(0));
    BOOST_CHECK(engine.getGameState().joueurs[1]->getTableau().estRevele(0));
    BOOST_CHECK_EQUAL(compterEvenements(engine.getEvenements(), engines::TypeEvenement::CARTE_REVELEE), 2);

    // Etape B : J2 (800) bouge avant J1 (300)
    engine.viderEvenements();
    engine.executerEtapeSuivante();
    BOOST_CHECK(engine.getGameState().etatPhase == state::EtatPhase::ETAPE_C_ELEMENTS_PLATEAU);
    BOOST_CHECK_EQUAL(engine.getGameState().joueurs[1]->getRobot().getPosition().PosX, 5);
    BOOST_CHECK_EQUAL(engine.getGameState().joueurs[1]->getRobot().getPosition().PosY, 4);
    BOOST_CHECK_EQUAL(engine.getGameState().joueurs[0]->getRobot().getPosition().PosX, 5);
    BOOST_CHECK_EQUAL(engine.getGameState().joueurs[0]->getRobot().getPosition().PosY, 5);
    BOOST_CHECK_EQUAL(compterEvenements(engine.getEvenements(), engines::TypeEvenement::ROBOT_POUSSE), 0);

    // Verification : un robot detruit par un adversaire plus rapide n'execute pas sa carte
    state::GameState gsKill;
    gsKill.plateau.Grille[5][6].ajouterElement(board::TypeCase::WELL, board::Orientation::NORD);
    gsKill.etatTour = state::EtatTour::EXECUTION_PHASES;
    gsKill.etatPhase = state::EtatPhase::ETAPE_B_DEPLACEMENT_ROBOTS;
    gsKill.numeroTour = 1;
    gsKill.phaseCourante = 1;
    gsKill.idGagnant = -1;

    auto killer = makeJoueur(1, {4, 5}, board::Orientation::EST);
    auto tk = killer->getTableau();
    tk.poserCarte(0, {10, players::TypeMouvement::AVANCER_1_CASE, 850, false});
    killer->setTableau(tk);

    auto victime = makeJoueur(2, {5, 5}, board::Orientation::OUEST);
    auto tv = victime->getTableau();
    tv.poserCarte(0, {11, players::TypeMouvement::AVANCER_1_CASE, 500, false});
    victime->setTableau(tv);

    gsKill.joueurs = {killer, victime};
    engines::GameEngine killEngine(gsKill);
    killEngine.executerEtapeSuivante();
    BOOST_CHECK(killEngine.getGameState().joueurs[1]->getRobot().estDetruit());
    BOOST_CHECK_EQUAL(killEngine.getGameState().joueurs[0]->getRobot().getPosition().PosX, 5);
}

BOOST_AUTO_TEST_CASE(DrapeauxDansLOrdreArchiveReparationEtEffacementRegistres) {
    state::GameState gs;
    gs.plateau.Drapeaux = {{1, {2, 2}}, {2, {4, 2}}};
    gs.plateau.Grille[4][4].ajouterElement(board::TypeCase::REPAIR_SITE_DOUBLE, board::Orientation::NORD);
    gs.etatTour = state::EtatTour::EXECUTION_PHASES;
    gs.etatPhase = state::EtatPhase::ETAPE_E_ENREGISTREMENT;
    gs.numeroTour = 1;
    gs.phaseCourante = 5;
    gs.idGagnant = -1;

    // J1 touche drapeau 2 AVANT drapeau 1 -> pas valide, mais archive mise a jour
    auto j1 = makeJoueur(1, {4, 2}, board::Orientation::NORD);
    auto t1 = j1->getTableau();
    for (int i = 0; i < 5; ++i) t1.poserCarte(i, {100 + i, players::TypeMouvement::AVANCER_1_CASE, 500, false});
    t1.ajouterDegats(5); // registre 4 verrouille
    j1->setTableau(t1);

    // J2 sur site de reparation double avec 6 degats -> repare 1 degat (deverrouille registre 3 et libere la carte)
    auto j2 = makeJoueur(2, {4, 4}, board::Orientation::NORD);
    auto t2 = j2->getTableau();
    for (int i = 0; i < 5; ++i) t2.poserCarte(i, {200 + i, players::TypeMouvement::AVANCER_1_CASE, 500, false});
    t2.ajouterDegats(6); // registres 3 et 4 verrouilles
    j2->setTableau(t2);

    gs.joueurs = {j1, j2};
    engines::GameEngine engine(gs);

    engine.executerEtapeSuivante(); // etapeE + preparerFinDeTour
    BOOST_REQUIRE(engine.getGameState().etatTour == state::EtatTour::PREPARATION_FIN_TOUR);
    BOOST_CHECK_EQUAL(engine.getGameState().idGagnant, -1);

    const auto& j1Res = *engine.getGameState().joueurs[0];
    BOOST_CHECK_EQUAL(j1Res.getDernierDrapeauTouche(), 0); // drapeau 2 ignore
    BOOST_CHECK_EQUAL(j1Res.getRobot().getArchive().PosX, 4);
    BOOST_CHECK_EQUAL(j1Res.getRobot().getArchive().PosY, 2);
    // Registres 0..3 effaces, registre 4 verrouille conserve
    for (int i = 0; i < 4; ++i) BOOST_CHECK(!j1Res.getTableau().getRegistre(i).has_value());
    BOOST_REQUIRE(j1Res.getTableau().getRegistre(4).has_value());
    BOOST_CHECK_EQUAL(j1Res.getTableau().getRegistre(4)->id, 104);

    const auto& j2Res = *engine.getGameState().joueurs[1];
    BOOST_CHECK_EQUAL(j2Res.getTableau().getDegats(), 5);
    BOOST_CHECK(!j2Res.getTableau().estVerrouille(3));
    BOOST_CHECK(!j2Res.getTableau().getRegistre(3).has_value()); // carte liberee
    BOOST_CHECK(j2Res.getTableau().estVerrouille(4));
    BOOST_CHECK(j2Res.getTableau().getRegistre(4).has_value());
    BOOST_CHECK_EQUAL(j2Res.getRobot().getArchive().PosX, 4);
    BOOST_CHECK_EQUAL(j2Res.getRobot().getArchive().PosY, 4);
    BOOST_CHECK_EQUAL(compterEvenements(engine.getEvenements(), engines::TypeEvenement::ROBOT_REPARE), 1);

    // Fin de tour -> nouveau tour incremente numeroTour
    engine.executerEtapeSuivante();
    BOOST_CHECK_EQUAL(engine.getGameState().numeroTour, 2);
    BOOST_CHECK(engine.getGameState().etatTour == state::EtatTour::PROGRAMMATION);
}

BOOST_AUTO_TEST_CASE(HorsTensionDeclarationActivationEtMaintien) {
    state::GameState gs;
    gs.etatTour = state::EtatTour::DECLARATION_HORS_TENSION;
    gs.numeroTour = 1;
    gs.phaseCourante = 1;
    gs.idGagnant = -1;

    auto j1 = makeJoueur(1, {1, 1}, board::Orientation::NORD);
    auto t1 = j1->getTableau();
    t1.poserCarte(4, {501, players::TypeMouvement::AVANCER_1_CASE, 500, true});
    t1.ajouterDegats(6);
    j1->setTableau(t1);

    auto j2 = makeJoueur(2, {2, 1}, board::Orientation::NORD);
    gs.joueurs = {j1, j2};

    engines::GameEngine engine(gs);
    BOOST_CHECK(engine.estEnAttenteActionJoueur());
    BOOST_CHECK(!engine.repondreMaintienHorsTension(1, true));
    BOOST_CHECK(!engine.declarerHorsTension(99, true));

    BOOST_CHECK(engine.declarerHorsTension(1, true));
    BOOST_CHECK(!engine.declarerHorsTension(1, false)); // deja declare
    BOOST_CHECK(engine.declarerHorsTension(2, false));
    BOOST_CHECK(!engine.estEnAttenteActionJoueur());

    // Nouveau tour : J1 passe hors tension, degats remis a 0, registres vides, evenement emis
    engine.viderEvenements();
    engine.demarrerNouveauTour();
    BOOST_REQUIRE(engine.getGameState().etatTour == state::EtatTour::PROGRAMMATION);

    const auto& j1HT = *engine.getGameState().joueurs[0];
    BOOST_CHECK(j1HT.getTableau().horsTensionActif);
    BOOST_CHECK(!j1HT.getTableau().horsTensionAnnonce);
    BOOST_CHECK_EQUAL(j1HT.getTableau().getDegats(), 0);
    BOOST_CHECK(!j1HT.getTableau().getRegistre(4).has_value());
    BOOST_CHECK(j1HT.getMain().empty());
    BOOST_CHECK(j1HT.aValideProgrammation);
    BOOST_CHECK_EQUAL(compterEvenements(engine.getEvenements(), engines::TypeEvenement::HORS_TENSION_ACTIVE), 1);

    // Tour suivant : J1 etait deja hors tension -> etat MAINTIEN_HORS_TENSION
    engine.demarrerNouveauTour();
    BOOST_REQUIRE(engine.getGameState().etatTour == state::EtatTour::MAINTIEN_HORS_TENSION);
    BOOST_CHECK(engine.estEnAttenteActionJoueur());
    BOOST_CHECK(!engine.declarerHorsTension(1, false));
    BOOST_CHECK(!engine.repondreMaintienHorsTension(99, true));

    // J1 choisit de rester hors tension : degats remis a 0, registres vides
    auto tDeg = engine.getGameState().joueurs[0]->getTableau();
    tDeg.setDegats(3);
    tDeg.poserCarte(0, {600, players::TypeMouvement::DEMI_TOUR, 10, true});
    const_cast<players::Joueur&>(*engine.getGameState().joueurs[0]).setTableau(tDeg);

    BOOST_CHECK(engine.repondreMaintienHorsTension(1, true));
    BOOST_CHECK(!engine.repondreMaintienHorsTension(1, false)); // deja repondu
    BOOST_CHECK(engine.getGameState().joueurs[0]->getTableau().horsTensionActif);
    BOOST_CHECK_EQUAL(engine.getGameState().joueurs[0]->getTableau().getDegats(), 0);
    BOOST_CHECK(!engine.getGameState().joueurs[0]->getTableau().getRegistre(0).has_value());
    BOOST_CHECK(!engine.estEnAttenteActionJoueur());

    // Tous les joueurs hors tension -> passe directement en DECLARATION_HORS_TENSION
    state::GameState gsTousHT;
    gsTousHT.etatTour = state::EtatTour::DISTRIBUTION;
    gsTousHT.numeroTour = 1;
    gsTousHT.phaseCourante = 1;
    gsTousHT.idGagnant = -1;
    auto solo = makeJoueur(1, {0, 0}, board::Orientation::NORD);
    auto ts = solo->getTableau();
    ts.horsTensionAnnonce = true;
    solo->setTableau(ts);
    gsTousHT.joueurs = {solo};

    engines::GameEngine engineTousHT(gsTousHT);
    engineTousHT.demarrerNouveauTour();
    BOOST_CHECK(engineTousHT.getGameState().etatTour == state::EtatTour::DECLARATION_HORS_TENSION);
}

BOOST_AUTO_TEST_CASE(SortieHorsTensionEtEliminationParLasers) {
    // 1. Sortir du mode hors tension via repondreMaintienHorsTension(id, false)
    state::GameState gsHT;
    gsHT.etatTour = state::EtatTour::MAINTIEN_HORS_TENSION;
    gsHT.numeroTour = 2;
    gsHT.phaseCourante = 1;
    gsHT.idGagnant = -1;

    auto j1 = makeJoueur(1, {2, 2}, board::Orientation::NORD, 3);
    auto t1 = j1->getTableau();
    t1.horsTensionActif = true;
    t1.setDegats(2);
    j1->setTableau(t1);
    j1->aReponduMaintienHorsTension = false;
    gsHT.joueurs = {j1};

    engines::GameEngine engineHT(gsHT);
    BOOST_CHECK(engineHT.repondreMaintienHorsTension(1, false));
    BOOST_CHECK(!engineHT.getGameState().joueurs[0]->getTableau().horsTensionActif);
    BOOST_CHECK_EQUAL(engineHT.getGameState().joueurs[0]->getTableau().getDegats(), 2); // non repare
    BOOST_CHECK(!engineHT.estEnAttenteActionJoueur());

    engineHT.executerEtapeSuivante(); // DISTRIBUTION -> PROGRAMMATION
    BOOST_REQUIRE(engineHT.getGameState().etatTour == state::EtatTour::PROGRAMMATION);
    BOOST_CHECK_EQUAL(engineHT.getGameState().joueurs[0]->getMain().size(), 7u); // 9 - 2 degats

    // 2. Destruction fatale pendant ETAPE_D_TIRS_LASERS -> PARTIE_TERMINEE immediate
    state::GameState gsLas;
    gsLas.plateau.Grille[3][3].ajouterElement(board::TypeCase::LASER_TRIPLE, board::Orientation::OUEST);
    gsLas.etatTour = state::EtatTour::EXECUTION_PHASES;
    gsLas.etatPhase = state::EtatPhase::ETAPE_D_TIRS_LASERS;
    gsLas.numeroTour = 1;
    gsLas.phaseCourante = 1;
    gsLas.idGagnant = -1;

    auto victime = makeJoueur(1, {4, 3}, board::Orientation::NORD, 1);
    auto tv = victime->getTableau();
    tv.setDegats(8); // +3 laser triple => >= 10 => detruit => 0 vie => elimine
    victime->setTableau(tv);
    auto survivant = makeJoueur(2, {10, 10}, board::Orientation::NORD, 3);
    gsLas.joueurs = {victime, survivant};

    engines::GameEngine engineLas(gsLas);
    engineLas.executerEtapeSuivante();
    BOOST_CHECK(engineLas.getGameState().joueurs[0]->estElimine());
    BOOST_CHECK(engineLas.getGameState().etatTour == state::EtatTour::PARTIE_TERMINEE);
    BOOST_CHECK_EQUAL(engineLas.getGameState().idGagnant, 2);
}

BOOST_AUTO_TEST_CASE(RespawnOrdreDestructionEtRemiseADeuxDegats) {
    state::GameState gs;
    gs.etatTour = state::EtatTour::PREPARATION_FIN_TOUR;
    gs.numeroTour = 2;
    gs.phaseCourante = 5;
    gs.idGagnant = -1;

    auto j1 = makeJoueur(1, {3, 3}, board::Orientation::NORD, 2);
    auto r1 = j1->getRobot();
    r1.detruire();
    j1->setRobot(r1);
    auto t1 = j1->getTableau();
    t1.poserCarte(4, {301, players::TypeMouvement::AVANCER_1_CASE, 500, false});
    t1.ajouterDegats(10);
    j1->setTableau(t1);
    j1->enAttenteRespawn = true;

    auto j2 = makeJoueur(2, {7, 7}, board::Orientation::EST, 2);
    auto r2 = j2->getRobot();
    r2.detruire();
    j2->setRobot(r2);
    j2->enAttenteRespawn = true;

    gs.joueurs = {j1, j2};
    gs.ordreDestructionTour = {2, 1}; // J2 doit reapparaitre avant J1

    engines::GameEngine engine(gs);
    BOOST_CHECK(engine.estEnAttenteActionJoueur());

    // J1 tente avant J2 -> refuse
    auto pos1 = engine.getPositionsRespawnValides(1);
    auto dir1 = engine.getDirectionsRespawnValides(1, pos1[0]);
    BOOST_CHECK(!engine.choisirRespawn(1, pos1[0], dir1[0], false));

    // J2 reapparait en premier
    auto pos2 = engine.getPositionsRespawnValides(2);
    auto dir2 = engine.getDirectionsRespawnValides(2, pos2[0]);
    BOOST_CHECK(!engine.choisirRespawn(2, {11, 11}, dir2[0], false)); // pos invalide
    BOOST_CHECK(engine.choisirRespawn(2, pos2[0], dir2[0], true));
    BOOST_CHECK(!engine.getGameState().joueurs[1]->enAttenteRespawn);
    BOOST_CHECK(!engine.getGameState().joueurs[1]->getRobot().estDetruit());
    BOOST_CHECK_EQUAL(engine.getGameState().joueurs[1]->getTableau().getDegats(), 2);
    BOOST_CHECK(engine.getGameState().joueurs[1]->getTableau().horsTensionAnnonce);

    // Maintenant J1 peut reapparaitre : ses registres sont vides et degats = 2
    BOOST_CHECK(engine.choisirRespawn(1, pos1[0], dir1[0], false));
    BOOST_CHECK(!engine.estEnAttenteActionJoueur());
    BOOST_CHECK(!engine.getGameState().joueurs[0]->getTableau().getRegistre(4).has_value());
    BOOST_CHECK_EQUAL(engine.getGameState().joueurs[0]->getTableau().getDegats(), 2);
    BOOST_CHECK(!engine.getGameState().joueurs[0]->getTableau().horsTensionAnnonce);
    BOOST_CHECK_EQUAL(compterEvenements(engine.getEvenements(), engines::TypeEvenement::ROBOT_REAPPARU), 2);
}

BOOST_AUTO_TEST_CASE(VueEvenementsPartieTermineeEtSaveLoadComplet) {
    board::Plateau plateau;
    plateau.loadPlateau(
        "assets/boards/Maelstrom.json",
        board::Orientation::NORD,
        "assets/boards/Docking_Bay_1.json"
    );

    auto j1 = makeJoueur(1, {0, 0}, board::Orientation::NORD);
    auto j2 = makeJoueur(2, {0, 0}, board::Orientation::NORD);
    engines::GameEngine engine(plateau, {j1, j2});
    engine.demarrerNouveauTour();

    const auto main1 = engine.getGameState().joueurs[0]->getMain();
    BOOST_REQUIRE_EQUAL(main1.size(), 9u);
    BOOST_CHECK(engine.soumettreProgrammation(1, {0, 1, 2, 3, 4}));

    // La vue pour J1 masque la main de J2 et garde celle de J1 (registres poses caches)
    auto vue = engine.getVuePourJoueur(1);
    BOOST_CHECK(vue.trouverJoueur(2)->getMain().empty());
    BOOST_CHECK_EQUAL(vue.trouverJoueur(1)->getTableau().getRegistre(0)->id, main1[0].id);

    // Sauvegarde / rechargement complet
    TempFileGuard tmp("test/client/Temporary/unit_test_engine_save.json");
    BOOST_CHECK(engine.save(file::path(tmp.path)));

    engines::GameEngine charge(state::GameState{});
    BOOST_CHECK(!charge.load(file::path("fichier_inexistant_save.json")));
    BOOST_CHECK(charge.load(file::path(tmp.path)));

    BOOST_CHECK_EQUAL(charge.getGameState().joueurs.size(), 2u);
    BOOST_CHECK_EQUAL(charge.getGameState().numeroTour, 1);
    BOOST_CHECK(charge.getGameState().etatTour == state::EtatTour::PROGRAMMATION);
    BOOST_CHECK(charge.getGameState().joueurs[0]->aValideProgrammation);
    BOOST_CHECK_EQUAL(charge.getGameState().joueurs[0]->getTableau().getRegistre(0)->id, main1[0].id);
    BOOST_CHECK_EQUAL(charge.getGameState().joueurs[1]->getMain().size(), 9u);
    // load() declenche autoSave() et emet PARTIE_SAUVEGARDEE
    // BOOST_CHECK_EQUAL(compterEvenements(charge.getEvenements(), engines::TypeEvenement::PARTIE_SAUVEGARDEE), 1);
    charge.viderEvenements();
    BOOST_CHECK(charge.getEvenements().empty());

    // Fichier JSON invalide
    TempFileGuard tmpBad("test/client/Temporary/unit_test_engine_bad.json");
    {
        std::ofstream ofs(tmpBad.path);
        ofs << "{ json invalide";
    }
    BOOST_CHECK(!charge.load(file::path(tmpBad.path)));

    // demarrerNouveauTour / executerEtapeSuivante sans effet quand PARTIE_TERMINEE
    state::GameState gsFin;
    gsFin.etatTour = state::EtatTour::PARTIE_TERMINEE;
    gsFin.numeroTour = 5;
    gsFin.phaseCourante = 3;
    gsFin.idGagnant = 1;
    gsFin.joueurs = {makeJoueur(1, {0, 0}, board::Orientation::NORD)};
    engines::GameEngine finEngine(gsFin);
    finEngine.demarrerNouveauTour();
    finEngine.executerEtapeSuivante();
    BOOST_CHECK(finEngine.getGameState().etatTour == state::EtatTour::PARTIE_TERMINEE);
    BOOST_CHECK_EQUAL(finEngine.getGameState().numeroTour, 5);
    BOOST_CHECK_EQUAL(finEngine.getGameState().phaseCourante, 3);
}

BOOST_AUTO_TEST_CASE(ReparationSimpleCheckpointsSequentielsEtVictoire) {
    // 1. Reparation simple (3 -> 2 et 0 -> 0) + robot detruit/elimine ignore sur drapeau et reparation
    state::GameState gs;
    gs.plateau.Drapeaux = {{1, {2, 2}}, {2, {4, 2}}, {3, {6, 2}}};
    gs.plateau.Grille[6][2].ajouterElement(board::TypeCase::REPAIR_SITE_SIMPLE, board::Orientation::NORD);
    gs.plateau.Grille[6][4].ajouterElement(board::TypeCase::REPAIR_SITE_SIMPLE, board::Orientation::NORD);
    gs.etatTour = state::EtatTour::EXECUTION_PHASES;
    gs.etatPhase = state::EtatPhase::ETAPE_E_ENREGISTREMENT;
    gs.numeroTour = 1;
    gs.phaseCourante = 5;
    gs.idGagnant = -1;

    auto jRep = makeJoueur(1, {2, 6}, board::Orientation::NORD);
    auto tRep = jRep->getTableau();
    tRep.setDegats(3);
    jRep->setTableau(tRep);

    auto jZero = makeJoueur(2, {4, 6}, board::Orientation::NORD); // 0 degat -> reste 0

    auto jDet = makeJoueur(3, {2, 2}, board::Orientation::NORD); // detruit sur drapeau 1 -> ignore
    auto rDet = jDet->getRobot();
    rDet.detruire();
    jDet->setRobot(rDet);

    auto jElim = makeJoueur(4, {2, 2}, board::Orientation::NORD, 0); // elimine sur drapeau 1 -> ignore

    gs.joueurs = {jRep, jZero, jDet, jElim};
    engines::GameEngine engine(gs);
    engine.executerEtapeSuivante(); // etapeE + preparerFinDeTour

    BOOST_CHECK_EQUAL(engine.getGameState().joueurs[0]->getTableau().getDegats(), 2);
    BOOST_CHECK_EQUAL(engine.getGameState().joueurs[0]->getRobot().getArchive().PosX, 2);
    BOOST_CHECK_EQUAL(engine.getGameState().joueurs[0]->getRobot().getArchive().PosY, 6);
    BOOST_CHECK_EQUAL(engine.getGameState().joueurs[1]->getTableau().getDegats(), 0);
    BOOST_CHECK_EQUAL(engine.getGameState().joueurs[2]->getDernierDrapeauTouche(), 0);
    BOOST_CHECK_EQUAL(engine.getGameState().joueurs[3]->getDernierDrapeauTouche(), 0);
    BOOST_CHECK_EQUAL(compterEvenements(engine.getEvenements(), engines::TypeEvenement::DRAPEAU_TOUCHE), 0);

    // 2. Checkpoints 1 -> 2 -> 3 dans l'ordre + toucher drapeau 1 deux fois ne duplique pas
    state::GameState gsWin;
    gsWin.plateau.Drapeaux = {{1, {2, 2}}, {2, {4, 2}}, {3, {6, 2}}};
    gsWin.etatTour = state::EtatTour::EXECUTION_PHASES;
    gsWin.etatPhase = state::EtatPhase::ETAPE_E_ENREGISTREMENT;
    gsWin.numeroTour = 1;
    gsWin.phaseCourante = 1;
    gsWin.idGagnant = -1;

    auto jWin = makeJoueur(1, {2, 2}, board::Orientation::EST);
    auto jOther = makeJoueur(2, {10, 10}, board::Orientation::NORD);
    gsWin.joueurs = {jWin, jOther};

    engines::GameEngine winEng(gsWin);
    // Drapeau 1 touche
    winEng.executerEtapeSuivante();
    BOOST_CHECK_EQUAL(winEng.getGameState().joueurs[0]->getDernierDrapeauTouche(), 1);
    BOOST_CHECK_EQUAL(winEng.getGameState().idGagnant, -1);
    BOOST_CHECK_EQUAL(compterEvenements(winEng.getEvenements(), engines::TypeEvenement::DRAPEAU_TOUCHE), 1);

    // Retour en ETAPE_E sur drapeau 1 : pas de nouveau DRAPEAU_TOUCHE
    winEng.viderEvenements();
    state::GameState gsDup = winEng.getGameState();
    gsDup.etatPhase = state::EtatPhase::ETAPE_E_ENREGISTREMENT;
    engines::GameEngine dupEng(gsDup);
    dupEng.executerEtapeSuivante();
    BOOST_CHECK_EQUAL(dupEng.getGameState().joueurs[0]->getDernierDrapeauTouche(), 1);
    BOOST_CHECK_EQUAL(compterEvenements(dupEng.getEvenements(), engines::TypeEvenement::DRAPEAU_TOUCHE), 0);

    // Drapeau 2 puis drapeau 3 => VICTOIRE et PARTIE_TERMINEE immediate
    state::GameState gs2 = dupEng.getGameState();
    auto r = gs2.joueurs[0]->getRobot();
    r.setPosition({4, 2});
    gs2.joueurs[0]->setRobot(r);
    gs2.etatPhase = state::EtatPhase::ETAPE_E_ENREGISTREMENT;
    engines::GameEngine eng2(gs2);
    eng2.executerEtapeSuivante();
    BOOST_CHECK_EQUAL(eng2.getGameState().joueurs[0]->getDernierDrapeauTouche(), 2);
    BOOST_CHECK_EQUAL(eng2.getGameState().joueurs[0]->getRobot().getArchive().PosX, 4);
    BOOST_CHECK_EQUAL(eng2.getGameState().idGagnant, -1);

    state::GameState gs3 = eng2.getGameState();
    r = gs3.joueurs[0]->getRobot();
    r.setPosition({6, 2});
    gs3.joueurs[0]->setRobot(r);
    gs3.etatPhase = state::EtatPhase::ETAPE_E_ENREGISTREMENT;
    engines::GameEngine eng3(gs3);
    eng3.executerEtapeSuivante();
    BOOST_CHECK_EQUAL(eng3.getGameState().joueurs[0]->getDernierDrapeauTouche(), 3);
    BOOST_CHECK_EQUAL(eng3.getGameState().idGagnant, 1);
    BOOST_CHECK(eng3.getGameState().etatTour == state::EtatTour::PARTIE_TERMINEE);
    BOOST_CHECK_EQUAL(compterEvenements(eng3.getEvenements(), engines::TypeEvenement::VICTOIRE), 1);
}

BOOST_AUTO_TEST_SUITE_END()
