#include <boost/test/unit_test.hpp>

#include "../../../src/client/board/Case_Plateau.h"
#include "../../../src/client/board/TypeCase.h"
#include "../../../src/client/board/Orientation.h"

#include <array>

BOOST_AUTO_TEST_SUITE(CasePlateauUnitSuite)

BOOST_AUTO_TEST_CASE(CaseVideEtCaseSimple) {
    board::Case_Plateau c;

    BOOST_CHECK(c.getElements().empty());
    BOOST_CHECK(!c.aUnMur(board::Orientation::NORD));
    BOOST_CHECK(!c.aUnMur(board::Orientation::EST));
    BOOST_CHECK(!c.aUnMur(board::Orientation::SUD));
    BOOST_CHECK(!c.aUnMur(board::Orientation::OUEST));
    BOOST_CHECK(!c.estPuits());
    BOOST_CHECK(!c.getTapis().has_value());
    BOOST_CHECK(!c.getRepoussoir(1).has_value());
    BOOST_CHECK(!c.getRepoussoir(2).has_value());
    BOOST_CHECK(!c.getEngrenage().has_value());
    BOOST_CHECK(!c.getLaser().has_value());
    BOOST_CHECK(!c.estReparationSimple());
    BOOST_CHECK(!c.estReparationDouble());
    BOOST_CHECK(!c.getNumeroQuaiDepart().has_value());

    // Une case contenant uniquement CASE_SIMPLE ne doit declencher aucun predicat special
    c.ajouterElement(board::TypeCase::CASE_SIMPLE, board::Orientation::EST);
    BOOST_CHECK_EQUAL(c.getElements().size(), 1u);
    BOOST_CHECK(!c.aUnMur(board::Orientation::EST));
    BOOST_CHECK(!c.estPuits());
    BOOST_CHECK(!c.getTapis().has_value());
    BOOST_CHECK(!c.getRepoussoir(1).has_value());
    BOOST_CHECK(!c.getRepoussoir(2).has_value());
    BOOST_CHECK(!c.getEngrenage().has_value());
    BOOST_CHECK(!c.getLaser().has_value());
    BOOST_CHECK(!c.estReparationSimple());
    BOOST_CHECK(!c.estReparationDouble());
    BOOST_CHECK(!c.getNumeroQuaiDepart().has_value());

    // viderElements sur case deja vide ne provoque pas d'erreur
    c.viderElements();
    BOOST_CHECK(c.getElements().empty());
    c.viderElements();
    BOOST_CHECK(c.getElements().empty());
}

BOOST_AUTO_TEST_CASE(ElementsMultiplesEtViderElements) {
    board::Case_Plateau c;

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
    BOOST_CHECK_EQUAL(c.getTapis()->type, board::TypeCase::CONV_DOUBLE_RIGHT);
    BOOST_CHECK_EQUAL(c.getTapis()->orientation, board::Orientation::EST);

    BOOST_REQUIRE(c.getRepoussoir(1).has_value());
    BOOST_CHECK_EQUAL(c.getRepoussoir(1)->type, board::TypeCase::PUSHER_ODD);
    BOOST_CHECK_EQUAL(c.getRepoussoir(1)->orientation, board::Orientation::SUD);

    BOOST_REQUIRE(c.getRepoussoir(2).has_value());
    BOOST_CHECK_EQUAL(c.getRepoussoir(2)->type, board::TypeCase::PUSHER_EVEN);
    BOOST_CHECK_EQUAL(c.getRepoussoir(2)->orientation, board::Orientation::OUEST);

    BOOST_REQUIRE(c.getEngrenage().has_value());
    BOOST_CHECK_EQUAL(c.getEngrenage()->type, board::TypeCase::GEAR_LEFT);

    BOOST_REQUIRE(c.getLaser().has_value());
    BOOST_CHECK_EQUAL(c.getLaser()->type, board::TypeCase::LASER_TRIPLE);
    BOOST_CHECK_EQUAL(c.getLaser()->orientation, board::Orientation::EST);

    BOOST_CHECK(c.estReparationSimple());
    BOOST_CHECK(c.estReparationDouble());

    BOOST_REQUIRE(c.getNumeroQuaiDepart().has_value());
    BOOST_CHECK_EQUAL(*c.getNumeroQuaiDepart(), 5);

    // Verification de l'ordre d'insertion conserve par getElements()
    BOOST_CHECK_EQUAL(c.getElements().front().type, board::TypeCase::MUR);
    BOOST_CHECK_EQUAL(c.getElements().back().type, board::TypeCase::START_DOCK_5);

    c.viderElements();
    BOOST_CHECK(c.getElements().empty());
    BOOST_CHECK(!c.aUnMur(board::Orientation::NORD));
    BOOST_CHECK(!c.estPuits());
    BOOST_CHECK(!c.getTapis().has_value());
    BOOST_CHECK(!c.getRepoussoir(1).has_value());
    BOOST_CHECK(!c.getRepoussoir(2).has_value());
    BOOST_CHECK(!c.getEngrenage().has_value());
    BOOST_CHECK(!c.getLaser().has_value());
    BOOST_CHECK(!c.estReparationSimple());
    BOOST_CHECK(!c.estReparationDouble());
    BOOST_CHECK(!c.getNumeroQuaiDepart().has_value());

    // Reajout possible apres viderElements
    c.ajouterElement(board::TypeCase::GEAR_RIGHT, board::Orientation::SUD);
    BOOST_REQUIRE(c.getEngrenage().has_value());
    BOOST_CHECK_EQUAL(c.getEngrenage()->type, board::TypeCase::GEAR_RIGHT);
    BOOST_CHECK_EQUAL(c.getEngrenage()->orientation, board::Orientation::SUD);
}

BOOST_AUTO_TEST_CASE(MursMultiplesEtIndependanceOrientation) {
    board::Case_Plateau c;
    c.ajouterElement(board::TypeCase::LASER_SIMPLE, board::Orientation::SUD);
    c.ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::OUEST);
    c.ajouterElement(board::TypeCase::MUR, board::Orientation::NORD);
    c.ajouterElement(board::TypeCase::MUR, board::Orientation::EST);

    BOOST_CHECK(c.aUnMur(board::Orientation::NORD));
    BOOST_CHECK(c.aUnMur(board::Orientation::EST));
    BOOST_CHECK(!c.aUnMur(board::Orientation::SUD));
    BOOST_CHECK(!c.aUnMur(board::Orientation::OUEST));
}

BOOST_AUTO_TEST_CASE(TousLesTypesDeTapisEtBornesEnum) {
    const std::array<board::TypeCase, 10> tousTapis = {
        board::TypeCase::CONV_SIMPLE_STRAIGHT,
        board::TypeCase::CONV_SIMPLE_RIGHT,
        board::TypeCase::CONV_SIMPLE_LEFT,
        board::TypeCase::CONV_SIMPLE_STRAIGHT_RIGHT,
        board::TypeCase::CONV_SIMPLE_STRAIGHT_LEFT,
        board::TypeCase::CONV_DOUBLE_STRAIGHT,
        board::TypeCase::CONV_DOUBLE_RIGHT,
        board::TypeCase::CONV_DOUBLE_LEFT,
        board::TypeCase::CONV_DOUBLE_STRAIGHT_RIGHT,
        board::TypeCase::CONV_DOUBLE_STRAIGHT_LEFT
    };

    for (auto type : tousTapis) {
        board::Case_Plateau c;
        c.ajouterElement(type, board::Orientation::SUD);
        auto tapis = c.getTapis();
        BOOST_REQUIRE(tapis.has_value());
        BOOST_CHECK_EQUAL(tapis->type, type);
        BOOST_CHECK_EQUAL(tapis->orientation, board::Orientation::SUD);
    }

    // Valeurs voisines dans TypeCase.h : ne doivent pas etre reconnues comme tapis
    board::Case_Plateau avant;
    avant.ajouterElement(board::TypeCase::REPAIR_SITE_DOUBLE, board::Orientation::NORD);
    BOOST_CHECK(!avant.getTapis().has_value());

    board::Case_Plateau apres;
    apres.ajouterElement(board::TypeCase::GEAR_RIGHT, board::Orientation::NORD);
    BOOST_CHECK(!apres.getTapis().has_value());

    // Plusieurs tapis sur la meme case : getTapis retourne le premier ajoute
    board::Case_Plateau multi;
    multi.ajouterElement(board::TypeCase::CONV_SIMPLE_LEFT, board::Orientation::EST);
    multi.ajouterElement(board::TypeCase::CONV_DOUBLE_STRAIGHT, board::Orientation::NORD);
    BOOST_REQUIRE(multi.getTapis().has_value());
    BOOST_CHECK_EQUAL(multi.getTapis()->type, board::TypeCase::CONV_SIMPLE_LEFT);
    BOOST_CHECK_EQUAL(multi.getTapis()->orientation, board::Orientation::EST);
}

BOOST_AUTO_TEST_CASE(RepoussoirsSelonPariteDePhase) {
    board::Case_Plateau cImpair;
    cImpair.ajouterElement(board::TypeCase::PUSHER_ODD, board::Orientation::NORD);
    BOOST_CHECK(cImpair.getRepoussoir(1).has_value());
    BOOST_CHECK(!cImpair.getRepoussoir(2).has_value());
    BOOST_CHECK(cImpair.getRepoussoir(3).has_value());
    BOOST_CHECK(!cImpair.getRepoussoir(4).has_value());
    BOOST_CHECK(cImpair.getRepoussoir(5).has_value());

    board::Case_Plateau cPair;
    cPair.ajouterElement(board::TypeCase::PUSHER_EVEN, board::Orientation::OUEST);
    BOOST_CHECK(!cPair.getRepoussoir(1).has_value());
    BOOST_CHECK(cPair.getRepoussoir(2).has_value());
    BOOST_CHECK(!cPair.getRepoussoir(3).has_value());
    BOOST_CHECK(cPair.getRepoussoir(4).has_value());
    BOOST_CHECK(!cPair.getRepoussoir(5).has_value());
    BOOST_CHECK(cPair.getRepoussoir(0).has_value());
}

BOOST_AUTO_TEST_CASE(EngrenagesLasersReparationsEtTousQuaisDepart) {
    // Engrenages
    for (auto g : {board::TypeCase::GEAR_RIGHT, board::TypeCase::GEAR_LEFT}) {
        board::Case_Plateau c;
        c.ajouterElement(g, board::Orientation::NORD);
        BOOST_REQUIRE(c.getEngrenage().has_value());
        BOOST_CHECK_EQUAL(c.getEngrenage()->type, g);
    }

    // Lasers
    for (auto l : {board::TypeCase::LASER_SIMPLE, board::TypeCase::LASER_DOUBLE, board::TypeCase::LASER_TRIPLE}) {
        board::Case_Plateau c;
        c.ajouterElement(l, board::Orientation::EST);
        BOOST_REQUIRE(c.getLaser().has_value());
        BOOST_CHECK_EQUAL(c.getLaser()->type, l);
        BOOST_CHECK_EQUAL(c.getLaser()->orientation, board::Orientation::EST);
    }

    // Sites de reparation mutuellement independants
    board::Case_Plateau repSimple;
    repSimple.ajouterElement(board::TypeCase::REPAIR_SITE_SIMPLE, board::Orientation::NORD);
    BOOST_CHECK(repSimple.estReparationSimple());
    BOOST_CHECK(!repSimple.estReparationDouble());

    board::Case_Plateau repDouble;
    repDouble.ajouterElement(board::TypeCase::REPAIR_SITE_DOUBLE, board::Orientation::NORD);
    BOOST_CHECK(!repDouble.estReparationSimple());
    BOOST_CHECK(repDouble.estReparationDouble());

    // Tous les quais de depart 1..8 (verifie aussi l'ordre contigu dans TypeCase.h)
    const std::array<board::TypeCase, 8> docks = {
        board::TypeCase::START_DOCK_1,
        board::TypeCase::START_DOCK_2,
        board::TypeCase::START_DOCK_3,
        board::TypeCase::START_DOCK_4,
        board::TypeCase::START_DOCK_5,
        board::TypeCase::START_DOCK_6,
        board::TypeCase::START_DOCK_7,
        board::TypeCase::START_DOCK_8
    };
    for (size_t i = 0; i < docks.size(); ++i) {
        board::Case_Plateau c;
        c.ajouterElement(board::TypeCase::CASE_SIMPLE, board::Orientation::EST);
        c.ajouterElement(docks[i], board::Orientation::NORD);
        auto num = c.getNumeroQuaiDepart();
        BOOST_REQUIRE(num.has_value());
        BOOST_CHECK_EQUAL(*num, static_cast<int>(i + 1));
    }

    // WELL est juste avant START_DOCK_1 dans TypeCase.h : ne doit pas etre un quai
    board::Case_Plateau puits;
    puits.ajouterElement(board::TypeCase::WELL, board::Orientation::NORD);
    BOOST_CHECK(puits.estPuits());
    BOOST_CHECK(!puits.getNumeroQuaiDepart().has_value());
}

BOOST_AUTO_TEST_SUITE_END()
