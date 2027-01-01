#include <boost/test/unit_test.hpp>

#include "../../../src/shared/board/Robot.h"
#include "../../../src/shared/board/Position.h"
#include "../../../src/shared/board/Orientation.h"

#include <array>

BOOST_AUTO_TEST_SUITE(RobotUnitSuite)

BOOST_AUTO_TEST_CASE(ConstructeurEtGettersInitiaux) {
    board::Robot r(2, {1, 2}, board::Orientation::NORD);
    BOOST_CHECK_EQUAL(r.getIdJoueur(), 2);
    BOOST_CHECK_EQUAL(r.getPosition().PosX, 1);
    BOOST_CHECK_EQUAL(r.getPosition().PosY, 2);
    BOOST_CHECK_EQUAL(r.getDirection(), board::Orientation::NORD);
    BOOST_CHECK_EQUAL(r.getArchive().PosX, 1);
    BOOST_CHECK_EQUAL(r.getArchive().PosY, 2);
    BOOST_CHECK(!r.estDetruit());

    // Deplacer le robot ne doit pas modifier son marqueur d'archive
    r.setPosition({7, 9});
    BOOST_CHECK_EQUAL(r.getPosition().PosX, 7);
    BOOST_CHECK_EQUAL(r.getPosition().PosY, 9);
    BOOST_CHECK_EQUAL(r.getArchive().PosX, 1);
    BOOST_CHECK_EQUAL(r.getArchive().PosY, 2);
}

BOOST_AUTO_TEST_CASE(OrientationEtTournerToutesValeurs) {
    const std::array<board::Orientation, 4> ordre = {
        board::Orientation::NORD,
        board::Orientation::EST,
        board::Orientation::SUD,
        board::Orientation::OUEST
    };

    // Cycle horaire complet (+1)
    board::Robot r1(1, {0, 0}, board::Orientation::NORD);
    r1.tourner(1);
    BOOST_CHECK_EQUAL(r1.getDirection(), board::Orientation::EST);
    r1.tourner(1);
    BOOST_CHECK_EQUAL(r1.getDirection(), board::Orientation::SUD);
    r1.tourner(1);
    BOOST_CHECK_EQUAL(r1.getDirection(), board::Orientation::OUEST);
    r1.tourner(1);
    BOOST_CHECK_EQUAL(r1.getDirection(), board::Orientation::NORD);

    // Cycle anti-horaire complet (-1)
    r1.tourner(-1);
    BOOST_CHECK_EQUAL(r1.getDirection(), board::Orientation::OUEST);
    r1.tourner(-1);
    BOOST_CHECK_EQUAL(r1.getDirection(), board::Orientation::SUD);
    r1.tourner(-1);
    BOOST_CHECK_EQUAL(r1.getDirection(), board::Orientation::EST);
    r1.tourner(-1);
    BOOST_CHECK_EQUAL(r1.getDirection(), board::Orientation::NORD);

    // Verification systematique depuis chaque direction et divers multiples
    const std::array<int, 11> rotations = {0, 1, -1, 2, -2, 3, -3, 4, -4, 5, -5};
    for (int start = 0; start < 4; ++start) {
        for (int q : rotations) {
            board::Robot r(1, {3, 3}, ordre[start]);
            r.tourner(q);
            const int attendu = (start + (q % 4) + 4) % 4;
            BOOST_CHECK_EQUAL(r.getDirection(), ordre[attendu]);
        }
    }

    // Grandes valeurs positives et negatives
    board::Robot rGrand(1, {0, 0}, board::Orientation::EST);
    rGrand.tourner(100);
    BOOST_CHECK_EQUAL(rGrand.getDirection(), board::Orientation::EST);
    rGrand.tourner(-101);
    BOOST_CHECK_EQUAL(rGrand.getDirection(), board::Orientation::NORD);
}

BOOST_AUTO_TEST_CASE(SettersPositionDirectionEtArchive) {
    board::Robot r(4, {2, 3}, board::Orientation::OUEST);

    r.setPosition({10, 14});
    r.setDirection(board::Orientation::SUD);
    r.setArchive({6, 8});

    BOOST_CHECK_EQUAL(r.getIdJoueur(), 4);
    BOOST_CHECK_EQUAL(r.getPosition().PosX, 10);
    BOOST_CHECK_EQUAL(r.getPosition().PosY, 14);
    BOOST_CHECK_EQUAL(r.getDirection(), board::Orientation::SUD);
    BOOST_CHECK_EQUAL(r.getArchive().PosX, 6);
    BOOST_CHECK_EQUAL(r.getArchive().PosY, 8);

    // Coordonnees hors plateau (ex. pendant une chute)
    r.setPosition({-1, 16});
    BOOST_CHECK_EQUAL(r.getPosition().PosX, -1);
    BOOST_CHECK_EQUAL(r.getPosition().PosY, 16);
}

BOOST_AUTO_TEST_CASE(CycleDeVieDestructionEtReapparition) {
    board::Robot r(7, {4, 5}, board::Orientation::EST);
    r.setArchive({2, 8});
    BOOST_CHECK(!r.estDetruit());

    r.detruire();
    BOOST_CHECK(r.estDetruit());
    // La destruction conserve l'etat connu (id, position, direction, archive)
    BOOST_CHECK_EQUAL(r.getIdJoueur(), 7);
    BOOST_CHECK_EQUAL(r.getPosition().PosX, 4);
    BOOST_CHECK_EQUAL(r.getPosition().PosY, 5);
    BOOST_CHECK_EQUAL(r.getDirection(), board::Orientation::EST);
    BOOST_CHECK_EQUAL(r.getArchive().PosX, 2);
    BOOST_CHECK_EQUAL(r.getArchive().PosY, 8);

    // Double appel sans effet indesirable
    r.detruire();
    BOOST_CHECK(r.estDetruit());

    // Reapparition : remet en vie a la nouvelle position/direction, preserve archive et id
    r.reapparaitre({6, 7}, board::Orientation::NORD);
    BOOST_CHECK(!r.estDetruit());
    BOOST_CHECK_EQUAL(r.getIdJoueur(), 7);
    BOOST_CHECK_EQUAL(r.getPosition().PosX, 6);
    BOOST_CHECK_EQUAL(r.getPosition().PosY, 7);
    BOOST_CHECK_EQUAL(r.getDirection(), board::Orientation::NORD);
    BOOST_CHECK_EQUAL(r.getArchive().PosX, 2);
    BOOST_CHECK_EQUAL(r.getArchive().PosY, 8);
}

BOOST_AUTO_TEST_SUITE_END()
