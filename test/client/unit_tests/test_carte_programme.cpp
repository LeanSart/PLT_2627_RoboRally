#include <boost/test/unit_test.hpp>

#include "../../../src/shared/players/CarteProgramme.h"
#include "../../../src/shared/players/TypeMouvement.h"

#include <algorithm>
#include <array>
#include <set>
#include <vector>

BOOST_AUTO_TEST_SUITE(CarteProgrammeUnitSuite)

BOOST_AUTO_TEST_CASE(InitialisationParDefautEtAgregat) {
    players::CarteProgramme defaut{};
    BOOST_CHECK_EQUAL(defaut.id, 0);
    BOOST_CHECK_EQUAL(static_cast<int>(defaut.type), static_cast<int>(players::TypeMouvement::AVANCER_1_CASE));
    BOOST_CHECK_EQUAL(defaut.vitesse, 0);
    BOOST_CHECK(!defaut.estCachee);

    players::CarteProgramme c{42, players::TypeMouvement::AVANCER_3_CASES, 810, true};
    BOOST_CHECK_EQUAL(c.id, 42);
    BOOST_CHECK_EQUAL(c.type, players::TypeMouvement::AVANCER_3_CASES);
    BOOST_CHECK_EQUAL(c.vitesse, 810);
    BOOST_CHECK(c.estCachee);
}

BOOST_AUTO_TEST_CASE(CopieEtModificationIndependante) {
    players::CarteProgramme originale{7, players::TypeMouvement::TOURNER_A_DROITE, 220, true};
    players::CarteProgramme copie = originale;

    copie.id = 99;
    copie.type = players::TypeMouvement::DEMI_TOUR;
    copie.vitesse = 30;
    copie.estCachee = false;

    BOOST_CHECK_EQUAL(originale.id, 7);
    BOOST_CHECK_EQUAL(originale.type, players::TypeMouvement::TOURNER_A_DROITE);
    BOOST_CHECK_EQUAL(originale.vitesse, 220);
    BOOST_CHECK(originale.estCachee);

    BOOST_CHECK_EQUAL(copie.id, 99);
    BOOST_CHECK_EQUAL(copie.type, players::TypeMouvement::DEMI_TOUR);
    BOOST_CHECK_EQUAL(copie.vitesse, 30);
    BOOST_CHECK(!copie.estCachee);
}

BOOST_AUTO_TEST_CASE(TousLesTypesMouvementEtTriParVitesse) {
    const std::array<players::TypeMouvement, 7> types = {
        players::TypeMouvement::AVANCER_1_CASE,
        players::TypeMouvement::AVANCER_2_CASES,
        players::TypeMouvement::AVANCER_3_CASES,
        players::TypeMouvement::RECULER_1_CASE,
        players::TypeMouvement::TOURNER_A_DROITE,
        players::TypeMouvement::TOURNER_A_GAUCHE,
        players::TypeMouvement::DEMI_TOUR
    };

    std::set<int> valeursUniques;
    for (auto t : types) {
        valeursUniques.insert(static_cast<int>(t));
    }
    BOOST_CHECK_EQUAL(valeursUniques.size(), 7u);

    std::vector<players::CarteProgramme> cartes = {
        {1, players::TypeMouvement::DEMI_TOUR, 20, true},
        {2, players::TypeMouvement::AVANCER_3_CASES, 820, false},
        {3, players::TypeMouvement::RECULER_1_CASE, 450, true},
        {4, players::TypeMouvement::AVANCER_1_CASE, 510, false},
        {5, players::TypeMouvement::TOURNER_A_GAUCHE, 110, true},
        {6, players::TypeMouvement::TOURNER_A_DROITE, 120, true},
        {7, players::TypeMouvement::AVANCER_2_CASES, 700, false}
    };

    // Ordre de resolution RoboRally : priorite (vitesse) decroissante
    std::sort(cartes.begin(), cartes.end(),
              [](const players::CarteProgramme& a, const players::CarteProgramme& b) {
                  return a.vitesse > b.vitesse;
              });

    BOOST_CHECK_EQUAL(cartes[0].id, 2);
    BOOST_CHECK_EQUAL(cartes[1].id, 7);
    BOOST_CHECK_EQUAL(cartes[2].id, 4);
    BOOST_CHECK_EQUAL(cartes[3].id, 3);
    BOOST_CHECK_EQUAL(cartes[4].id, 6);
    BOOST_CHECK_EQUAL(cartes[5].id, 5);
    BOOST_CHECK_EQUAL(cartes[6].id, 1);
}

BOOST_AUTO_TEST_SUITE_END()
