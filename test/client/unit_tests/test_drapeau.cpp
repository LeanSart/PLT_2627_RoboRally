#include <boost/test/unit_test.hpp>

#include "../../../src/client/board/Drapeau.h"
#include "../../../src/client/board/Position.h"

#include <vector>

BOOST_AUTO_TEST_SUITE(DrapeauUnitSuite)

BOOST_AUTO_TEST_CASE(ConstructionEtAttributs) {
    board::Drapeau d1(1, board::Position{3, 7});
    BOOST_CHECK_EQUAL(d1.id, 1);
    BOOST_CHECK_EQUAL(d1.pos.PosX, 3);
    BOOST_CHECK_EQUAL(d1.pos.PosY, 7);

    // Avec position par defaut (-1, -1)
    board::Drapeau dDefaut(0, board::Position{});
    BOOST_CHECK_EQUAL(dDefaut.id, 0);
    BOOST_CHECK_EQUAL(dDefaut.pos.PosX, -1);
    BOOST_CHECK_EQUAL(dDefaut.pos.PosY, -1);

    // Aux coins d'un plateau 12x12
    board::Drapeau dOrigine(2, {0, 0});
    BOOST_CHECK_EQUAL(dOrigine.id, 2);
    BOOST_CHECK_EQUAL(dOrigine.pos.PosX, 0);
    BOOST_CHECK_EQUAL(dOrigine.pos.PosY, 0);

    board::Drapeau dCoin(3, {11, 11});
    BOOST_CHECK_EQUAL(dCoin.id, 3);
    BOOST_CHECK_EQUAL(dCoin.pos.PosX, 11);
    BOOST_CHECK_EQUAL(dCoin.pos.PosY, 11);
}

BOOST_AUTO_TEST_CASE(CopieCollectionEtModification) {
    std::vector<board::Drapeau> drapeaux;
    drapeaux.emplace_back(1, board::Position{0, 10});
    drapeaux.emplace_back(2, board::Position{5, 5});
    drapeaux.emplace_back(3, board::Position{11, 2});

    BOOST_REQUIRE_EQUAL(drapeaux.size(), 3u);
    BOOST_CHECK_EQUAL(drapeaux[0].id, 1);
    BOOST_CHECK_EQUAL(drapeaux[1].pos.PosX, 5);
    BOOST_CHECK_EQUAL(drapeaux[1].pos.PosY, 5);
    BOOST_CHECK_EQUAL(drapeaux[2].id, 3);
    BOOST_CHECK_EQUAL(drapeaux[2].pos.PosX, 11);
    BOOST_CHECK_EQUAL(drapeaux[2].pos.PosY, 2);

    // Copie independante
    board::Drapeau copie = drapeaux[0];
    copie.id = 9;
    copie.pos = copie.pos.avancer(board::Orientation::EST, 2);

    BOOST_CHECK_EQUAL(drapeaux[0].id, 1);
    BOOST_CHECK_EQUAL(drapeaux[0].pos.PosX, 0);
    BOOST_CHECK_EQUAL(drapeaux[0].pos.PosY, 10);
    BOOST_CHECK_EQUAL(copie.id, 9);
    BOOST_CHECK_EQUAL(copie.pos.PosX, 2);
    BOOST_CHECK_EQUAL(copie.pos.PosY, 10);
}

BOOST_AUTO_TEST_SUITE_END()
