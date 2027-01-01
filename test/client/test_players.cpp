//
// Created by npolo on 30/11/2026.
//

#include <boost/test/unit_test.hpp>

#include "../../src/shared/players/TableauDeBord.h"
#include "../../src/shared/players/Joueur.h"
#include "../../src/shared/players/JoueurIA.h"
#include "../../src/shared/players/NiveauIA.h"
#include "../../src/shared/players/CarteProgramme.h"
#include "../../src/shared/players/PaquetCartes.h"

BOOST_AUTO_TEST_SUITE(PlayersSuite)

BOOST_AUTO_TEST_CASE(TableauDeBordDegatsVerrousEtVies) {
    players::TableauDeBord t(3);
    BOOST_CHECK_EQUAL(t.getVies(), 3);
    BOOST_CHECK_EQUAL(t.getDegats(), 0);
    BOOST_CHECK_EQUAL(t.nbCartesADistribuer(), 9);
    BOOST_CHECK(!t.estElimine());

    // 4 degats : aucun registre verrouille
    auto v0 = t.ajouterDegats(4);
    BOOST_CHECK(v0.empty());
    BOOST_CHECK_EQUAL(t.nbCartesADistribuer(), 5);

    // Poser et reveler/masquer une carte
    players::CarteProgramme c1{10, players::TypeMouvement::AVANCER_1_CASE, 500, true};
    BOOST_CHECK(t.poserCarte(0, c1));
    BOOST_CHECK(t.poserCarte(4, c1));
    BOOST_CHECK(!t.poserCarte(-1, c1));
    BOOST_CHECK(!t.poserCarte(5, c1));

    t.revelerRegistre(0);
    BOOST_CHECK(t.estRevele(0));
    t.masquerRegistre(0);
    BOOST_CHECK(!t.estRevele(0));
    BOOST_CHECK(!t.estRevele(99));
    BOOST_CHECK(t.poserCarte(3, c1));
    t.revelerRegistre(99);  // hors bornes -> sans effet
    t.masquerRegistre(99);  // hors bornes -> sans effet

    // +2 degats => 6 degats => verrous sur registres 4 et 3
    auto v1 = t.ajouterDegats(2);
    BOOST_CHECK_EQUAL(v1.size(), 2u);
    BOOST_CHECK(t.estVerrouille(4));
    BOOST_CHECK(t.estVerrouille(3));
    BOOST_CHECK(!t.estVerrouille(2));
    BOOST_CHECK(!t.estVerrouille(-1));
    BOOST_CHECK(!t.poserCarte(4, c1)); // impossible sur registre verrouille

    // Effacer non verrouilles garde le registre 4 et vide le registre 0
    auto def = t.effacerNonVerrouilles();
    BOOST_CHECK_EQUAL(def.size(), 1u);
    BOOST_CHECK(!t.getRegistre(0).has_value());
    BOOST_CHECK(t.getRegistre(4).has_value());
    BOOST_CHECK(!t.getRegistre(-1).has_value());

    // Reparer 1 degat => passe a 5 => deverrouille le registre 3
    t.reparerDegats();
    BOOST_CHECK_EQUAL(t.getDegats(), 5);
    BOOST_CHECK(!t.estVerrouille(3));
    BOOST_CHECK(t.estVerrouille(4));

    // setDegats et viderTousRegistres
    t.setDegats(7);
    BOOST_CHECK(t.estVerrouille(2));
    auto tout = t.viderTousRegistres();
    BOOST_CHECK_EQUAL(tout.size(), 1u);
    BOOST_CHECK(!t.estVerrouille(4));

    // Vies et elimination
    t.perdreUneVie();
    t.perdreUneVie();
    t.perdreUneVie();
    t.perdreUneVie(); // reste a 0
    BOOST_CHECK_EQUAL(t.getVies(), 0);
    BOOST_CHECK(t.estElimine());
}

BOOST_AUTO_TEST_CASE(JoueurGettersSettersEtProgrammation) {
    players::TableauDeBord t(2);
    board::Robot r(1, {2, 3}, board::Orientation::EST);
    players::Joueur j(t, r);

    j.setId(42);
    j.setName("Alice");
    j.setQuaiDepart(3);
    j.setDernierDrapeauTouche(1);
    j.setMain({{1, players::TypeMouvement::DEMI_TOUR, 50, true}});

    BOOST_CHECK_EQUAL(j.getId(), 42);
    BOOST_CHECK_EQUAL(j.getName(), "Alice");
    BOOST_CHECK_EQUAL(j.getQuaiDepart(), 3);
    BOOST_CHECK_EQUAL(j.getDernierDrapeauTouche(), 1);
    BOOST_CHECK_EQUAL(j.getMain().size(), 1u);
    BOOST_CHECK_EQUAL(j.estIA(),false);
    BOOST_CHECK(j.peutProgrammer());

    auto tHT = j.getTableau();
    tHT.horsTensionActif = true;
    j.setTableau(tHT);
    BOOST_CHECK(!j.peutProgrammer());

    tHT.horsTensionActif = false;
    tHT.perdreUneVie();
    tHT.perdreUneVie();
    j.setTableau(tHT);
    BOOST_CHECK(j.estElimine());
    BOOST_CHECK(!j.peutProgrammer());
}

BOOST_AUTO_TEST_CASE(PaquetCartesPiocheDefausseEtRecyclage) {
    players::PaquetCartes<players::CarteProgramme> paquet;
    BOOST_CHECK(paquet.estVide());
    auto vide = paquet.piocherUne();
    BOOST_CHECK_EQUAL(vide.id, 0);

    paquet.initialiser({
        {1, players::TypeMouvement::AVANCER_1_CASE, 100, true},
        {2, players::TypeMouvement::TOURNER_A_DROITE, 200, true}
    });
    BOOST_CHECK(!paquet.estVide());
    BOOST_CHECK_EQUAL(paquet.taillePioche(), 2u);
    BOOST_CHECK_EQUAL(paquet.tailleDefausse(), 0u);

    auto c1 = paquet.piocherUne();
    auto c2 = paquet.piocherUne();
    BOOST_CHECK_EQUAL(paquet.taillePioche(), 0u);

    paquet.defausser(c1);
    paquet.defausser(c2);
    BOOST_CHECK_EQUAL(paquet.tailleDefausse(), 2u);
    BOOST_CHECK(!paquet.estVide());

    // Recyclage automatique de la defausse
    auto c3 = paquet.piocherUne();
    BOOST_CHECK(c3.id == 1 || c3.id == 2);
    BOOST_CHECK_EQUAL(paquet.taillePioche(), 1u);
    BOOST_CHECK_EQUAL(paquet.tailleDefausse(), 0u);
}

BOOST_AUTO_TEST_CASE(JoueurAI){
    players::TableauDeBord t(2);
    board::Robot r(1, {2, 3}, board::Orientation::EST);
    players::JoueurIA j(t, r, players::NiveauIA::Facile);
    //BOOST_CHECK_EQUAL(j.niveau, players::NiveauIA::Facile);
    j.setId(42);
    j.setName("Alice");
    j.setQuaiDepart(3);
    j.setDernierDrapeauTouche(1);
    j.setMain({{1, players::TypeMouvement::DEMI_TOUR, 50, true}});

    BOOST_CHECK_EQUAL(j.getId(), 42);
    BOOST_CHECK_EQUAL(j.getName(), "Alice");
    BOOST_CHECK_EQUAL(j.getQuaiDepart(), 3);
    BOOST_CHECK_EQUAL(j.getDernierDrapeauTouche(), 1);
    BOOST_CHECK_EQUAL(j.getMain().size(), 1u);
    BOOST_CHECK_EQUAL(j.estIA(),true);
    BOOST_CHECK(j.peutProgrammer());

    auto tHT = j.getTableau();
    tHT.horsTensionActif = true;
    j.setTableau(tHT);
    BOOST_CHECK(!j.peutProgrammer());

    tHT.horsTensionActif = false;
    tHT.perdreUneVie();
    tHT.perdreUneVie();
    j.setTableau(tHT);
    BOOST_CHECK(j.estElimine());
    BOOST_CHECK(!j.peutProgrammer());
}

BOOST_AUTO_TEST_SUITE_END()