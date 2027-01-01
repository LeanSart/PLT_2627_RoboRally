#include <boost/test/unit_test.hpp>

#include "../../../src/shared/board/Position.h"
#include "../../../src/shared/board/Orientation.h"

BOOST_AUTO_TEST_SUITE(PositionUnitSuite)

BOOST_AUTO_TEST_CASE(ConstructeursParDefautEtParametre) {
    board::Position defaut;
    BOOST_CHECK_EQUAL(defaut.PosX, -1);
    BOOST_CHECK_EQUAL(defaut.PosY, -1);

    board::Position origine{0, 0};
    BOOST_CHECK_EQUAL(origine.PosX, 0);
    BOOST_CHECK_EQUAL(origine.PosY, 0);

    board::Position standard{7, 11};
    BOOST_CHECK_EQUAL(standard.PosX, 7);
    BOOST_CHECK_EQUAL(standard.PosY, 11);

    board::Position negative{-3, -8};
    BOOST_CHECK_EQUAL(negative.PosX, -3);
    BOOST_CHECK_EQUAL(negative.PosY, -8);
}

BOOST_AUTO_TEST_CASE(AvancerToutesDirectionsEtDistanceParDefaut) {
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

    // Direction invalide : position inchangee
    auto invalide = p.avancer(static_cast<board::Orientation>(99));
    BOOST_CHECK_EQUAL(invalide.PosX, 5);
    BOOST_CHECK_EQUAL(invalide.PosY, 5);

    // La position d'origine ne doit pas etre modifiee
    BOOST_CHECK_EQUAL(p.PosX, 5);
    BOOST_CHECK_EQUAL(p.PosY, 5);
}

BOOST_AUTO_TEST_CASE(AvancerDistancesNulleNegativeEtEnchainement) {
    board::Position p{4, 6};

    auto zeroN = p.avancer(board::Orientation::NORD, 0);
    auto zeroE = p.avancer(board::Orientation::EST, 0);
    BOOST_CHECK_EQUAL(zeroN.PosX, 4);
    BOOST_CHECK_EQUAL(zeroN.PosY, 6);
    BOOST_CHECK_EQUAL(zeroE.PosX, 4);
    BOOST_CHECK_EQUAL(zeroE.PosY, 6);

    // Distance negative = deplacement dans la direction opposee
    auto negN = p.avancer(board::Orientation::NORD, -2);
    BOOST_CHECK_EQUAL(negN.PosX, 4);
    BOOST_CHECK_EQUAL(negN.PosY, 8);

    auto negE = p.avancer(board::Orientation::EST, -3);
    BOOST_CHECK_EQUAL(negE.PosX, 1);
    BOOST_CHECK_EQUAL(negE.PosY, 6);

    auto negS = p.avancer(board::Orientation::SUD, -1);
    BOOST_CHECK_EQUAL(negS.PosX, 4);
    BOOST_CHECK_EQUAL(negS.PosY, 5);

    auto negO = p.avancer(board::Orientation::OUEST, -4);
    BOOST_CHECK_EQUAL(negO.PosX, 8);
    BOOST_CHECK_EQUAL(negO.PosY, 6);

    // Grande distance pouvant sortir des bornes d'un plateau standard
    auto loin = p.avancer(board::Orientation::EST, 20);
    BOOST_CHECK_EQUAL(loin.PosX, 24);
    BOOST_CHECK_EQUAL(loin.PosY, 6);

    // Aller-retour complet
    auto retour = p.avancer(board::Orientation::NORD, 3)
                   .avancer(board::Orientation::EST, 2)
                   .avancer(board::Orientation::SUD, 3)
                   .avancer(board::Orientation::OUEST, 2);
    BOOST_CHECK_EQUAL(retour.PosX, p.PosX);
    BOOST_CHECK_EQUAL(retour.PosY, p.PosY);
}

BOOST_AUTO_TEST_SUITE_END()
