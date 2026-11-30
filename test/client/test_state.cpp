//
// Created by npolo on 30/11/2026.
//

#include <boost/test/unit_test.hpp>

#include "../../src/client/state/GameState.h"

BOOST_AUTO_TEST_SUITE(StateSuite)

BOOST_AUTO_TEST_CASE(TrouverJoueurEtGetRobotEn) {
    state::GameState gs;

    players::Joueur j1(players::TableauDeBord(3), board::Robot(1, {2, 2}, board::Orientation::NORD));
    j1.setId(1);

    board::Robot r2(2, {4, 4}, board::Orientation::SUD);
    r2.detruire();
    players::Joueur j2(players::TableauDeBord(3), r2);
    j2.setId(2);

    players::TableauDeBord t3(1);
    t3.perdreUneVie(); // elimine
    players::Joueur j3(t3, board::Robot(3, {6, 6}, board::Orientation::EST));
    j3.setId(3);

    gs.joueurs = {j1, j2, j3};

    BOOST_REQUIRE(gs.trouverJoueur(1) != nullptr);
    BOOST_CHECK_EQUAL(gs.trouverJoueur(1)->getId(), 1);
    BOOST_CHECK(gs.trouverJoueur(99) == nullptr);

    BOOST_REQUIRE(gs.getRobotEn({2, 2}) != nullptr);
    BOOST_CHECK_EQUAL(gs.getRobotEn({2, 2})->getId(), 1);
    BOOST_CHECK(gs.getRobotEn({4, 4}) == nullptr); // robot detruit
    BOOST_CHECK(gs.getRobotEn({6, 6}) == nullptr); // joueur elimine
    BOOST_CHECK(gs.getRobotEn({0, 0}) == nullptr); // case vide
}

BOOST_AUTO_TEST_CASE(CreerVuePourJoueurMasqueAdversaires) {
    state::GameState gs;

    players::TableauDeBord t1(3);
    t1.poserCarte(0, {10, players::TypeMouvement::AVANCER_1_CASE, 500, true});
    players::Joueur j1(t1, board::Robot(1, {0, 0}, board::Orientation::NORD));
    j1.setId(1);
    j1.setMain({{11, players::TypeMouvement::RECULER_1_CASE, 400, true}});

    players::TableauDeBord t2(3);
    t2.poserCarte(0, {20, players::TypeMouvement::AVANCER_2_CASES, 700, true});  // non revelee, non verrouillee
    t2.poserCarte(1, {21, players::TypeMouvement::DEMI_TOUR, 50, false});        // revelee
    t2.ajouterDegats(5); // verrouille registre 4
    t2.poserCarte(4, {22, players::TypeMouvement::AVANCER_3_CASES, 800, true});  // ne passera pas car verrouille, testons avant verrou:
    players::TableauDeBord t2b(3);
    t2b.poserCarte(0, {20, players::TypeMouvement::AVANCER_2_CASES, 700, true});
    t2b.poserCarte(1, {21, players::TypeMouvement::DEMI_TOUR, 50, false});
    t2b.poserCarte(4, {22, players::TypeMouvement::AVANCER_3_CASES, 800, false});
    t2b.ajouterDegats(5); // verrouille registre 4

    players::Joueur j2(t2b, board::Robot(2, {1, 1}, board::Orientation::SUD));
    j2.setId(2);
    j2.setMain({{30, players::TypeMouvement::TOURNER_A_DROITE, 300, true}});

    gs.joueurs = {j1, j2};

    auto vue = gs.creerVuePourJoueur(1);
    // Joueur 1 garde sa main et sa carte
    BOOST_CHECK_EQUAL(vue.trouverJoueur(1)->getMain().size(), 1u);
    BOOST_CHECK_EQUAL(vue.trouverJoueur(1)->getTableau().getRegistre(0)->id, 10);

    // Joueur 2 perd sa main et son registre 0 est masque
    const auto* adv = vue.trouverJoueur(2);
    BOOST_CHECK(adv->getMain().empty());
    BOOST_CHECK_EQUAL(adv->getTableau().getRegistre(0)->id, -1);
    BOOST_CHECK(adv->getTableau().getRegistre(0)->estCachee);
    BOOST_CHECK_EQUAL(adv->getTableau().getRegistre(1)->id, 21); // deja revele
    BOOST_CHECK_EQUAL(adv->getTableau().getRegistre(4)->id, 22); // verrouille
}

BOOST_AUTO_TEST_SUITE_END()