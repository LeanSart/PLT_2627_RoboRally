//
// Created by npolo on 30/11/2026.
//

#include <boost/test/unit_test.hpp>

#include "../../src/shared/board/Position.h"
#include "../../src/shared/board/Orientation.h"
#include "../../src/shared/board/TypeCase.h"
#include "../../src/shared/board/Case_Plateau.h"
#include "../../src/shared/board/Robot.h"
#include "../../src/shared/board/Plateau.h"
#include "../../src/shared/board/Drapeau.h"

#include <stdexcept>

BOOST_AUTO_TEST_SUITE(BoardSuite)

BOOST_AUTO_TEST_CASE(PositionAvancerToutesDirections) {
    board::Position p{5, 5};

    auto n = p.avancer(board::Orientation::NORD);
    BOOST_CHECK_EQUAL(n.PosX, 5);
    BOOST_CHECK_EQUAL(n.PosY, 4);

    auto s = p.avancer(board::Orientation::SUD, 3);
    BOOST_CHECK_EQUAL(s.PosX, 5);
    BOOST_CHECK_EQUAL(s.PosY, 8);

    auto e = p.avancer(board::Orientation::EST, 2);
    BOOST_CHECK_EQUAL(e.PosX, 7);
    BOOST_CHECK_EQUAL(e.PosY, 5);

    auto o = p.avancer(board::Orientation::OUEST);
    BOOST_CHECK_EQUAL(o.PosX, 4);
    BOOST_CHECK_EQUAL(o.PosY, 5);

    auto def = p.avancer(static_cast<board::Orientation>(99));
    BOOST_CHECK_EQUAL(def.PosX, 5);
    BOOST_CHECK_EQUAL(def.PosY, 5);
}

BOOST_AUTO_TEST_CASE(CasePlateauElementsEtGetters) {
    board::Case_Plateau c;

    // Case vide : tout est faux / nullopt
    BOOST_CHECK(!c.aUnMur(board::Orientation::NORD));
    BOOST_CHECK(!c.estPuits());
    BOOST_CHECK(!c.getTapis().has_value());
    BOOST_CHECK(!c.getRepoussoir(1).has_value());
    BOOST_CHECK(!c.getEngrenage().has_value());
    BOOST_CHECK(!c.getLaser().has_value());
    BOOST_CHECK(!c.estReparationSimple());
    BOOST_CHECK(!c.estReparationDouble());
    BOOST_CHECK(!c.getNumeroQuaiDepart().has_value());

    // Ajout d'elements divers
    c.ajouterElement(board::TypeCase::MUR, board::Orientation::NORD);
    c.ajouterElement(board::TypeCase::WELL, board::Orientation::NORD);
    c.ajouterElement(board::TypeCase::CONV_DOUBLE_RIGHT, board::Orientation::EST);
    c.ajouterElement(board::TypeCase::PUSHER_ODD, board::Orientation::SUD);
    c.ajouterElement(board::TypeCase::PUSHER_EVEN, board::Orientation::OUEST);
    c.ajouterElement(board::TypeCase::GEAR_LEFT, board::Orientation::NORD);
    c.ajouterElement(board::TypeCase::LASER_TRIPLE, board::Orientation::EST);
    c.ajouterElement(board::TypeCase::REPAIR_SITE_SIMPLE, board::Orientation::NORD);
    c.ajouterElement(board::TypeCase::REPAIR_SITE_DOUBLE, board::Orientation::NORD);
    c.ajouterElement(board::TypeCase::START_DOCK_5, board::Orientation::SUD);

    BOOST_CHECK_EQUAL(c.getElements().size(), 10u);
    BOOST_CHECK(c.aUnMur(board::Orientation::NORD));
    BOOST_CHECK(!c.aUnMur(board::Orientation::EST));
    BOOST_CHECK(c.estPuits());
    BOOST_REQUIRE(c.getTapis().has_value());
    BOOST_CHECK(c.getTapis()->type == board::TypeCase::CONV_DOUBLE_RIGHT);
    BOOST_REQUIRE(c.getRepoussoir(1).has_value());
    BOOST_CHECK(c.getRepoussoir(1)->type == board::TypeCase::PUSHER_ODD);
    BOOST_REQUIRE(c.getRepoussoir(2).has_value());
    BOOST_CHECK(c.getRepoussoir(2)->type == board::TypeCase::PUSHER_EVEN);
    BOOST_REQUIRE(c.getEngrenage().has_value());
    BOOST_CHECK(c.getEngrenage()->type == board::TypeCase::GEAR_LEFT);
    BOOST_REQUIRE(c.getLaser().has_value());
    BOOST_CHECK(c.getLaser()->type == board::TypeCase::LASER_TRIPLE);
    BOOST_CHECK(c.estReparationSimple());
    BOOST_CHECK(c.estReparationDouble());
    BOOST_REQUIRE(c.getNumeroQuaiDepart().has_value());
    BOOST_CHECK_EQUAL(*c.getNumeroQuaiDepart(), 5);

    c.viderElements();
    BOOST_CHECK(c.getElements().empty());
}

BOOST_AUTO_TEST_CASE(RobotCycleDeVie) {
    board::Robot r(2, {1, 2}, board::Orientation::NORD);
    BOOST_CHECK_EQUAL(r.getIdJoueur(), 2);
    BOOST_CHECK_EQUAL(r.getPosition().PosX, 1);
    BOOST_CHECK_EQUAL(r.getPosition().PosY, 2);
    BOOST_CHECK(r.getDirection() == board::Orientation::NORD);
    BOOST_CHECK_EQUAL(r.getArchive().PosX, 1);
    BOOST_CHECK(!r.estDetruit());

    r.tourner(1);
    BOOST_CHECK(r.getDirection() == board::Orientation::EST);
    r.tourner(2);
    BOOST_CHECK(r.getDirection() == board::Orientation::OUEST);
    r.tourner(-1);
    BOOST_CHECK(r.getDirection() == board::Orientation::SUD);

    r.setPosition({4, 5});
    r.setDirection(board::Orientation::EST);
    r.setArchive({4, 5});
    BOOST_CHECK_EQUAL(r.getPosition().PosX, 4);
    BOOST_CHECK(r.getDirection() == board::Orientation::EST);
    BOOST_CHECK_EQUAL(r.getArchive().PosY, 5);

    r.detruire();
    BOOST_CHECK(r.estDetruit());

    r.reapparaitre({6, 7}, board::Orientation::NORD);
    BOOST_CHECK(!r.estDetruit());
    BOOST_CHECK_EQUAL(r.getPosition().PosX, 6);
    BOOST_CHECK_EQUAL(r.getPosition().PosY, 7);
    BOOST_CHECK(r.getDirection() == board::Orientation::NORD);
}

BOOST_AUTO_TEST_CASE(PlateauLimitesMursAdjacenceEtQuais) {
    board::Plateau p;
    BOOST_CHECK_THROW(
    p.loadPlateau("fichier_inexistant.json", board::Orientation::NORD, "assets/boards/Docking_Bay_Test.json"),
    std::runtime_error
    );
    BOOST_CHECK_THROW(
    p.loadPlateau("assets/boards/CellTest.json", board::Orientation::NORD, "docking_inexistant.json"),
    std::runtime_error
    );
    BOOST_CHECK_THROW(
    p.loadPlateau("test/client/test_boards/bad_syntax.json", board::Orientation::NORD, "test/client/test_boards/Docking_Bay_Test.json"),
    std::runtime_error
    );
    BOOST_CHECK_THROW(
    p.loadPlateau("test/client/test_boards/missing_width.json", board::Orientation::NORD, "test/client/test_boards/Docking_Bay_Test.json"),
    std::invalid_argument
    );
    BOOST_CHECK_THROW(
    p.loadPlateau("test/client/test_boards/width_10.json", board::Orientation::NORD, "test/client/test_boards/Docking_Bay_Test.json"),
    std::invalid_argument
    );
    BOOST_CHECK_THROW(
    p.loadPlateau("test/client/test_boards/missing_height.json", board::Orientation::NORD, "test/client/test_boards/Docking_Bay_Test.json"),
    std::invalid_argument
    );

// 5. Champ "grid" manquant ou taille incohérente avec width*height (std::invalid_argument)
    BOOST_CHECK_THROW(
    p.loadPlateau("test/client/test_boards/missing_grid.json", board::Orientation::NORD, "test/client/test_boards/Docking_Bay_Test.json"),
    std::invalid_argument
    );
    BOOST_CHECK_THROW(
    p.loadPlateau("test/client/test_boards/wrong_grid_size.json", board::Orientation::NORD, "test/client/test_boards/Docking_Bay_Test.json"),
    std::invalid_argument
    );
    p.loadPlateau("test/client/test_boards/CellTest.json", board::Orientation::NORD, "test/client/test_boards/Docking_Bay_Test.json");
    BOOST_CHECK_EQUAL(p.Grille.at(0).at(11).getElements()[0].type, board::TypeCase::REPAIR_SITE_SIMPLE);
    p.loadPlateau("test/client/test_boards/CellTest.json", board::Orientation::EST,  "test/client/test_boards/Docking_Bay_Test.json");
    BOOST_CHECK_EQUAL(p.Grille.at(11).at(11).getElements()[0].type, board::TypeCase::REPAIR_SITE_SIMPLE);
    p.loadPlateau("test/client/test_boards/CellTest.json", board::Orientation::SUD,  "test/client/test_boards/Docking_Bay_Test.json");
    BOOST_CHECK_EQUAL(p.Grille.at(11).at(0).getElements()[0].type, board::TypeCase::REPAIR_SITE_SIMPLE);
    p.loadPlateau("test/client/test_boards/CellTest.json", board::Orientation::OUEST,"test/client/test_boards/Docking_Bay_Test.json");
    BOOST_CHECK_EQUAL(p.Grille.at(0).at(0).getElements()[0].type, board::TypeCase::REPAIR_SITE_SIMPLE);
    BOOST_CHECK_EQUAL(p.getLargeur(), 12);
    BOOST_CHECK_EQUAL(p.getHauteur(), 16);

    BOOST_CHECK(p.estDansLimites({0, 0}));
    BOOST_CHECK(p.estDansLimites({11, 11}));
    BOOST_CHECK(!p.estDansLimites({-1, 0}));
    BOOST_CHECK(!p.estDansLimites({0, -1}));
    BOOST_CHECK(!p.estDansLimites({12, 0}));
    BOOST_CHECK(!p.estDansLimites({0, 16}));

    BOOST_CHECK_NO_THROW(p.getCase({0, 0}));
    BOOST_CHECK_THROW(p.getCase({-1, 0}), std::out_of_range);
    BOOST_CHECK_THROW(p.getCase({0, 16}), std::out_of_range);

    // Mur sur (3,3) a l'EST bloque le passage EST depuis (3,3) et OUEST depuis (4,3)
    p.Grille[3][3].ajouterElement(board::TypeCase::MUR, board::Orientation::EST);
    BOOST_CHECK(p.passageBloque({3, 3}, board::Orientation::EST));
    BOOST_CHECK(p.passageBloque({4, 3}, board::Orientation::OUEST));
    BOOST_CHECK(!p.passageBloque({3, 3}, board::Orientation::NORD));

    // Puits ignore dans getCaseAdjacentesValides
    p.Grille[4][5].ajouterElement(board::TypeCase::WELL, board::Orientation::NORD);
    auto adjCentre = p.getCaseAdjacentesValides({5, 5});
    BOOST_CHECK_EQUAL(adjCentre.size(), 7u); // 8 voisines - 1 puits
    auto adjCoin = p.getCaseAdjacentesValides({0, 0});
    BOOST_CHECK_EQUAL(adjCoin.size(), 3u);

    p.Grille[6][6].ajouterElement(board::TypeCase::MUR, board::Orientation::SUD);
    BOOST_CHECK(p.passageBloque({6, 6}, board::Orientation::SUD));
    BOOST_CHECK(p.passageBloque({6, 7}, board::Orientation::NORD));
    p.Grille[6][6].ajouterElement(board::TypeCase::MUR, board::Orientation::NORD);
    BOOST_CHECK(p.passageBloque({6, 6}, board::Orientation::NORD));
    BOOST_CHECK(p.passageBloque({6, 5}, board::Orientation::SUD));

    auto q1 = p.trouverQuaiDepart(1);
    BOOST_REQUIRE(q1.has_value());
    BOOST_CHECK_EQUAL(q1->numero, 1);
    BOOST_CHECK(!p.trouverQuaiDepart(99).has_value());
}

BOOST_AUTO_TEST_SUITE_END()