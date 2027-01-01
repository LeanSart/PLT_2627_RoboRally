#include <boost/test/unit_test.hpp>

#include "../../../src/shared/state/Sauvegarde.h"
#include "../../../src/shared/state/GameState.h"
#include "../../../src/shared/state/EtatTour.h"
#include "../../../src/shared/state/EtatPhase.h"
#include "../../../src/shared/players/Joueur.h"
#include "../../../src/shared/players/JoueurIA.h"
#include "../../../src/shared/players/NiveauIA.h"
#include "../../../src/shared/players/TableauDeBord.h"
#include "../../../src/shared/players/PaquetCartes.h"
#include "../../../src/shared/players/CarteProgramme.h"
#include "../../../src/shared/players/TypeMouvement.h"
#include "../../../src/shared/board/Plateau.h"
#include "../../../src/shared/board/Robot.h"
#include "../../../src/shared/board/Orientation.h"
#include "../../../src/shared/file/path.h"
#include "../../../src/shared/file/file.h"

#include <cstdio>
#include <fstream>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace {

struct TempFileGuard {
    std::string path;
    explicit TempFileGuard(std::string p) : path(std::move(p)) {}
    ~TempFileGuard() {
        std::remove(path.c_str());
        std::remove((path + ".tmp").c_str());
    }
};

} // namespace

BOOST_AUTO_TEST_SUITE(SauvegardeUnitSuite)

BOOST_AUTO_TEST_CASE(SauvegarderEtChargerEtatCompletHumainEtIA) {
    state::GameState gs;
    gs.plateau.loadPlateau(
        "assets/boards/Maelstrom.json",
        board::Orientation::EST,
        "assets/boards/Docking_Bay_2.json"
    );
    gs.etatTour = state::EtatTour::EXECUTION_PHASES;
    gs.etatPhase = state::EtatPhase::ETAPE_D_TIRS_LASERS;
    gs.numeroTour = 4;
    gs.phaseCourante = 3;
    gs.idGagnant = -1;
    gs.ordreDestructionTour = {2, 1};
    gs.degatsEnAttenteValidation = {{1, 2}, {2, 3}};

    // Joueur 1 : humain, 6 degats (registres 3 et 4 verrouilles), registre 0 revele, 1 cache, 2 vide
    board::Robot r1(1, {4, 7}, board::Orientation::SUD);
    r1.setArchive({2, 10});
    players::TableauDeBord t1(2);
    t1.poserCarte(0, {11, players::TypeMouvement::AVANCER_2_CASES, 680, false});
    t1.poserCarte(1, {12, players::TypeMouvement::TOURNER_A_GAUCHE, 150, true});
    t1.poserCarte(3, {14, players::TypeMouvement::AVANCER_1_CASE, 520, true});
    t1.poserCarte(4, {15, players::TypeMouvement::DEMI_TOUR, 30, true});
    t1.ajouterDegats(6); // verrouille et revele 3 et 4
    auto j1 = std::make_shared<players::Joueur>(t1, r1);
    j1->setId(1);
    j1->setName("Alice");
    j1->setQuaiDepart(3);
    j1->setDernierDrapeauTouche(2);
    j1->aValideProgrammation = true;
    j1->aReponduMaintienHorsTension = false;
    j1->aDeclareHorsTension = true;
    j1->enAttenteRespawn = false;
    j1->setMain({{21, players::TypeMouvement::RECULER_1_CASE, 440, true}});

    // Joueur 2 : IA Difficile, detruit, hors tension actif et annonce
    board::Robot r2(2, {9, 3}, board::Orientation::OUEST);
    r2.setArchive({6, 14});
    r2.detruire();
    players::TableauDeBord t2(1);
    t2.horsTensionActif = true;
    t2.horsTensionAnnonce = true;
    auto j2 = std::make_shared<players::JoueurIA>(t2, r2, players::NiveauIA::Difficile);
    j2->setId(2);
    j2->setName("BotDifficile");
    j2->setQuaiDepart(5);
    j2->setDernierDrapeauTouche(1);
    j2->enAttenteRespawn = true;

    gs.joueurs = {j1, j2};

    players::PaquetCartes<players::CarteProgramme> paquet;
    paquet.setCartes(
        {
            {31, players::TypeMouvement::AVANCER_3_CASES, 800, true},
            {32, players::TypeMouvement::TOURNER_A_DROITE, 240, true}
        },
        {
            {41, players::TypeMouvement::DEMI_TOUR, 10, true}
        }
    );
    const bool lasersInitial = true;

    TempFileGuard tmp("test/client/Temporary/unit_save_complet.json");
    BOOST_REQUIRE(state::Sauvegarde::sauvegarder(file::path(tmp.path), gs, paquet, lasersInitial));
    BOOST_CHECK(file::file::exists(file::path(tmp.path)));
    BOOST_CHECK(!file::file::exists(file::path(tmp.path + ".tmp")));

    state::GameState charge;
    players::PaquetCartes<players::CarteProgramme> paquetCharge;
    bool lasersCharge = false;
    BOOST_REQUIRE(state::Sauvegarde::charger(file::path(tmp.path), charge, paquetCharge, lasersCharge));

    // Etat global
    BOOST_CHECK_EQUAL(charge.plateau.nom, "Maelstrom");
    BOOST_CHECK_EQUAL(charge.plateau.getDockingBay(), "Docking_Bay_2");
    BOOST_CHECK_EQUAL(charge.plateau.getOrientation(), board::Orientation::EST);
    BOOST_CHECK(charge.etatTour == state::EtatTour::EXECUTION_PHASES);
    BOOST_CHECK(charge.etatPhase == state::EtatPhase::ETAPE_D_TIRS_LASERS);
    BOOST_CHECK_EQUAL(charge.numeroTour, 4);
    BOOST_CHECK_EQUAL(charge.phaseCourante, 3);
    BOOST_CHECK_EQUAL(charge.idGagnant, -1);
    BOOST_CHECK(lasersCharge);
    BOOST_REQUIRE_EQUAL(charge.ordreDestructionTour.size(), 2u);
    BOOST_CHECK_EQUAL(charge.ordreDestructionTour[0], 2);
    BOOST_CHECK_EQUAL(charge.ordreDestructionTour[1], 1);
    BOOST_REQUIRE_EQUAL(charge.degatsEnAttenteValidation.size(), 2u);
    BOOST_CHECK_EQUAL(charge.degatsEnAttenteValidation.at(1), 2);
    BOOST_CHECK_EQUAL(charge.degatsEnAttenteValidation.at(2), 3);

    // Joueur 1 (humain)
    BOOST_REQUIRE_EQUAL(charge.joueurs.size(), 2u);
    const auto& cj1 = *charge.joueurs[0];
    BOOST_CHECK(!cj1.estIA());
    BOOST_CHECK_EQUAL(cj1.getId(), 1);
    BOOST_CHECK_EQUAL(cj1.getName(), "Alice");
    BOOST_CHECK_EQUAL(cj1.getQuaiDepart(), 3);
    BOOST_CHECK_EQUAL(cj1.getDernierDrapeauTouche(), 2);
    BOOST_CHECK(cj1.aValideProgrammation);
    BOOST_CHECK(!cj1.aReponduMaintienHorsTension);
    BOOST_CHECK(cj1.aDeclareHorsTension);
    BOOST_CHECK(!cj1.enAttenteRespawn);
    BOOST_CHECK_EQUAL(cj1.getRobot().getPosition().PosX, 4);
    BOOST_CHECK_EQUAL(cj1.getRobot().getPosition().PosY, 7);
    BOOST_CHECK_EQUAL(cj1.getRobot().getDirection(), board::Orientation::SUD);
    BOOST_CHECK_EQUAL(cj1.getRobot().getArchive().PosX, 2);
    BOOST_CHECK_EQUAL(cj1.getRobot().getArchive().PosY, 10);
    BOOST_CHECK(!cj1.getRobot().estDetruit());
    BOOST_CHECK_EQUAL(cj1.getTableau().getVies(), 2);
    BOOST_CHECK_EQUAL(cj1.getTableau().getDegats(), 6);
    BOOST_CHECK_EQUAL(cj1.getTableau().getRegistre(0)->id, 11);
    BOOST_CHECK(cj1.getTableau().estRevele(0));
    BOOST_CHECK(!cj1.getTableau().estVerrouille(0));
    BOOST_CHECK_EQUAL(cj1.getTableau().getRegistre(1)->id, 12);
    BOOST_CHECK(!cj1.getTableau().estRevele(1));
    BOOST_CHECK(!cj1.getTableau().getRegistre(2).has_value());
    BOOST_CHECK_EQUAL(cj1.getTableau().getRegistre(3)->id, 14);
    BOOST_CHECK(cj1.getTableau().estVerrouille(3));
    BOOST_CHECK(cj1.getTableau().estRevele(3));
    BOOST_CHECK_EQUAL(cj1.getTableau().getRegistre(4)->id, 15);
    BOOST_CHECK(cj1.getTableau().estVerrouille(4));
    BOOST_CHECK(cj1.getTableau().estRevele(4));
    BOOST_REQUIRE_EQUAL(cj1.getMain().size(), 1u);
    BOOST_CHECK_EQUAL(cj1.getMain()[0].id, 21);
    BOOST_CHECK_EQUAL(cj1.getMain()[0].type, players::TypeMouvement::RECULER_1_CASE);
    BOOST_CHECK_EQUAL(cj1.getMain()[0].vitesse, 440);

    // Joueur 2 (IA Difficile)
    const auto& cj2 = *charge.joueurs[1];
    BOOST_CHECK(cj2.estIA());
    auto* iaPtr = dynamic_cast<players::JoueurIA*>(charge.joueurs[1].get());
    BOOST_REQUIRE(iaPtr != nullptr);
    BOOST_CHECK_EQUAL(iaPtr->getNiveau(), players::NiveauIA::Difficile);
    BOOST_CHECK_EQUAL(cj2.getName(), "BotDifficile");
    BOOST_CHECK(cj2.getRobot().estDetruit());
    BOOST_CHECK(cj2.getTableau().horsTensionActif);
    BOOST_CHECK(cj2.getTableau().horsTensionAnnonce);
    BOOST_CHECK(cj2.enAttenteRespawn);
    BOOST_CHECK_EQUAL(cj2.getTableau().getVies(), 1);

    // Paquet exact (ordre pioche et defausse preserve)
    BOOST_REQUIRE_EQUAL(paquetCharge.taillePioche(), 2u);
    BOOST_CHECK_EQUAL(paquetCharge.getPioche()[0].id, 31);
    BOOST_CHECK_EQUAL(paquetCharge.getPioche()[1].id, 32);
    BOOST_REQUIRE_EQUAL(paquetCharge.tailleDefausse(), 1u);
    BOOST_CHECK_EQUAL(paquetCharge.getDefausse()[0].id, 41);
}

BOOST_AUTO_TEST_CASE(ChargerAncienneSauvegardeSansPaquetExclutCartesDetenues) {
    TempFileGuard tmp("test/client/Temporary/unit_save_no_paquet.json");
    {
        std::ofstream ofs(tmp.path);
        ofs << R"({
  "version": 1,
  "nb_joueurs": 1,
  "plateau": "Maelstrom",
  "orientation_plateau": 0,
  "docking_bay": "Docking_Bay_1",
  "etat": {
    "etatTour": 2,
    "etatPhase": 0,
    "numeroTour": 2,
    "phaseCourante": 1,
    "idGagnant": -1,
    "lasersDejaTiresCettePhase": false,
    "ordreDestructionTour": [],
    "degatsEnAttenteValidation": [],
    "joueurs": [
      {
        "id": 1,
        "nom": "Legacy",
        "quaiDepart": 1,
        "dernierDrapeauTouche": 0,
        "ia": false,
        "robot": { "position": {"x": 5, "y": 14}, "direction": 0, "archive": {"x": 5, "y": 14}, "detruit": false },
        "tableau": {
          "vies": 3,
          "degats": 0,
          "horsTensionActif": false,
          "horsTensionAnnonce": false,
          "registres": [
            { "carte": {"id": 1, "type": 6, "vitesse": 10}, "verrouille": false, "revele": false },
            { "carte": {"id": 2, "type": 6, "vitesse": 20}, "verrouille": false, "revele": false },
            null, null, null
          ]
        },
        "main": [
          {"id": 10, "type": 5, "vitesse": 130},
          {"id": 84, "type": 2, "vitesse": 840}
        ]
      }
    ]
  }
})";
    }

    state::GameState gs;
    players::PaquetCartes<players::CarteProgramme> paquet;
    bool lasers = true;
    BOOST_REQUIRE(state::Sauvegarde::charger(file::path(tmp.path), gs, paquet, lasers));
    BOOST_CHECK(!lasers);
    // 84 - 4 cartes detenues (ids 1, 2, 10, 84) = 80
    BOOST_CHECK_EQUAL(paquet.taillePioche(), 80u);
    BOOST_CHECK_EQUAL(paquet.tailleDefausse(), 0u);
    std::set<int> ids;
    for (const auto& c : paquet.getPioche()) ids.insert(c.id);
    BOOST_CHECK_EQUAL(ids.count(1), 0u);
    BOOST_CHECK_EQUAL(ids.count(2), 0u);
    BOOST_CHECK_EQUAL(ids.count(10), 0u);
    BOOST_CHECK_EQUAL(ids.count(84), 0u);
}

BOOST_AUTO_TEST_CASE(ChargerNouvellePartieFormatConfigScreenEtClampNbJoueurs) {
    // 1. Mix humain + IA avec noms personnalises
    TempFileGuard tmpCfg("test/client/Temporary/unit_save_config.json");
    {
        std::ofstream ofs(tmpCfg.path);
        ofs << R"({
  "plateau": "Maelstrom",
  "orientation_plateau": 0,
  "docking_bay": "Docking_Bay_1",
  "joueurs": [
    {"nom": "Humain1", "ia": false},
    {"nom": "IA_Moyen", "ia": true, "niveau_ia": 1}
  ]
})";
    }

    state::GameState gs;
    players::PaquetCartes<players::CarteProgramme> paquet;
    bool lasers = true;
    BOOST_REQUIRE(state::Sauvegarde::charger(file::path(tmpCfg.path), gs, paquet, lasers));
    BOOST_CHECK(!lasers);
    BOOST_CHECK(gs.etatTour == state::EtatTour::DISTRIBUTION);
    BOOST_CHECK(gs.etatPhase == state::EtatPhase::ETAPE_A_REVELATION);
    BOOST_CHECK_EQUAL(gs.numeroTour, 1);
    BOOST_CHECK_EQUAL(gs.phaseCourante, 1);
    BOOST_CHECK_EQUAL(gs.idGagnant, -1);
    BOOST_CHECK_EQUAL(paquet.taillePioche(), 84u);
    BOOST_REQUIRE_EQUAL(gs.joueurs.size(), 2u);
    BOOST_CHECK_EQUAL(gs.joueurs[0]->getName(), "Humain1");
    BOOST_CHECK(!gs.joueurs[0]->estIA());
    BOOST_CHECK_EQUAL(gs.joueurs[0]->getRobot().getPosition().PosX, 5); // quai 1
    BOOST_CHECK_EQUAL(gs.joueurs[0]->getRobot().getPosition().PosY, 14);
    BOOST_CHECK_EQUAL(gs.joueurs[1]->getName(), "IA_Moyen");
    BOOST_CHECK(gs.joueurs[1]->estIA());
    BOOST_CHECK_EQUAL(gs.joueurs[1]->getRobot().getPosition().PosX, 6); // quai 2

    // 2. Clamp nb_joueurs sans tableau "joueurs" : 0 -> 1, 12 -> 8
    TempFileGuard tmpMin("test/client/Temporary/unit_save_min.json");
    TempFileGuard tmpMax("test/client/Temporary/unit_save_max.json");
    {
        std::ofstream f1(tmpMin.path);
        f1 << R"({"nb_joueurs": 0, "plateau": "Maelstrom", "docking_bay": "Docking_Bay_1"})";
        std::ofstream f2(tmpMax.path);
        f2 << R"({"nb_joueurs": 12, "plateau": "Maelstrom", "docking_bay": "Docking_Bay_1"})";
    }
    BOOST_REQUIRE(state::Sauvegarde::charger(file::path(tmpMin.path), gs, paquet, lasers));
    BOOST_CHECK_EQUAL(gs.joueurs.size(), 1u);
    BOOST_CHECK_EQUAL(gs.joueurs[0]->getName(), "Joueur 1");

    BOOST_REQUIRE(state::Sauvegarde::charger(file::path(tmpMax.path), gs, paquet, lasers));
    BOOST_CHECK_EQUAL(gs.joueurs.size(), 8u);
    BOOST_CHECK_EQUAL(gs.joueurs[7]->getName(), "Joueur 8");
}

BOOST_AUTO_TEST_CASE(ErreursEtPreservationEtatLorsEchecChargement) {
    state::GameState gs;
    gs.numeroTour = 7;
    gs.idGagnant = 3;
    players::PaquetCartes<players::CarteProgramme> paquet;
    bool lasers = true;

    // Ecriture dans un dossier inexistant -> false
    BOOST_CHECK(!state::Sauvegarde::sauvegarder(
        file::path("dossier_inexistant_xyz/save.json"), gs, paquet, lasers
    ));

    // Fichier inexistant
    BOOST_CHECK(!state::Sauvegarde::charger(file::path("fichier_save_absent.json"), gs, paquet, lasers));
    BOOST_CHECK_EQUAL(gs.numeroTour, 7);
    BOOST_CHECK(lasers);

    // JSON invalide
    TempFileGuard tmpBad("test/client/Temporary/unit_save_bad_json.json");
    {
        std::ofstream ofs(tmpBad.path);
        ofs << "{ pas du json";
    }
    BOOST_CHECK(!state::Sauvegarde::charger(file::path(tmpBad.path), gs, paquet, lasers));
    BOOST_CHECK_EQUAL(gs.numeroTour, 7);

    // Plateau inexistant
    TempFileGuard tmpNoBoard("test/client/Temporary/unit_save_no_board.json");
    {
        std::ofstream ofs(tmpNoBoard.path);
        ofs << R"({"nb_joueurs": 2, "plateau": "PlateauInexistant", "docking_bay": "Docking_Bay_1"})";
    }
    BOOST_CHECK(!state::Sauvegarde::charger(file::path(tmpNoBoard.path), gs, paquet, lasers));
    BOOST_CHECK_EQUAL(gs.numeroTour, 7);

    // Section "etat" invalide (joueurs non-tableau)
    TempFileGuard tmpBadEtat("test/client/Temporary/unit_save_bad_etat.json");
    {
        std::ofstream ofs(tmpBadEtat.path);
        ofs << R"({"plateau": "Maelstrom", "docking_bay": "Docking_Bay_1", "etat": {"joueurs": 42}})";
    }
    BOOST_CHECK(!state::Sauvegarde::charger(file::path(tmpBadEtat.path), gs, paquet, lasers));
    BOOST_CHECK_EQUAL(gs.numeroTour, 7);
    BOOST_CHECK_EQUAL(gs.idGagnant, 3);
}

BOOST_AUTO_TEST_CASE(DockingBayParDefautEtEcrasementSauvegarde) {
    state::GameState gs;
    gs.plateau.nom = "Maelstrom"; // getDockingBay() vide -> "Docking_Bay_1"
    gs.numeroTour = 2;
    gs.phaseCourante = 1;
    gs.idGagnant = -1;
    gs.etatTour = state::EtatTour::PROGRAMMATION;
    gs.etatPhase = state::EtatPhase::ETAPE_A_REVELATION;
    auto j1 = std::make_shared<players::Joueur>(players::TableauDeBord(3), board::Robot(1, {5, 14}, board::Orientation::NORD));
    gs.joueurs = {j1};
    players::PaquetCartes<players::CarteProgramme> paquet;

    TempFileGuard tmp("test/client/Temporary/unit_save_overwrite.json");
    BOOST_REQUIRE(state::Sauvegarde::sauvegarder(file::path(tmp.path), gs, paquet, false));

    // Ecrasement avec un nouveau numero de tour
    gs.numeroTour = 9;
    BOOST_REQUIRE(state::Sauvegarde::sauvegarder(file::path(tmp.path), gs, paquet, true));

    state::GameState charge;
    players::PaquetCartes<players::CarteProgramme> pq;
    bool lasers = false;
    BOOST_REQUIRE(state::Sauvegarde::charger(file::path(tmp.path), charge, pq, lasers));
    BOOST_CHECK_EQUAL(charge.plateau.getDockingBay(), "Docking_Bay_1");
    BOOST_CHECK_EQUAL(charge.numeroTour, 9);
    BOOST_CHECK(lasers);
}

BOOST_AUTO_TEST_SUITE_END()
