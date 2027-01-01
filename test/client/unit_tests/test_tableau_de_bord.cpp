#include <boost/test/unit_test.hpp>

#include "../../../src/shared/players/TableauDeBord.h"
#include "../../../src/shared/players/CarteProgramme.h"
#include "../../../src/shared/players/TypeMouvement.h"

#include <array>
#include <vector>

namespace {

players::CarteProgramme carte(int id, int vitesse = 500, bool cachee = true) {
    return {id, players::TypeMouvement::AVANCER_1_CASE, vitesse, cachee};
}

} // namespace

BOOST_AUTO_TEST_SUITE(TableauDeBordUnitSuite)

BOOST_AUTO_TEST_CASE(ConstructeursEtEtatInitial) {
    players::TableauDeBord def;
    BOOST_CHECK_EQUAL(def.getVies(), 3);
    BOOST_CHECK_EQUAL(def.getDegats(), 0);
    BOOST_CHECK_EQUAL(def.nbCartesADistribuer(), 9);
    BOOST_CHECK(!def.estElimine());
    BOOST_CHECK(!def.horsTensionActif);
    BOOST_CHECK(!def.horsTensionAnnonce);

    for (int i = 0; i < 5; ++i) {
        BOOST_CHECK(!def.getRegistre(i).has_value());
        BOOST_CHECK(!def.estVerrouille(i));
        BOOST_CHECK(!def.estRevele(i));
    }

    players::TableauDeBord zero(0);
    BOOST_CHECK_EQUAL(zero.getVies(), 0);
    BOOST_CHECK(zero.estElimine());

    players::TableauDeBord cinq(5);
    BOOST_CHECK_EQUAL(cinq.getVies(), 5);
    BOOST_CHECK(!cinq.estElimine());
}

BOOST_AUTO_TEST_CASE(NbCartesADistribuerSelonDegats) {
    players::TableauDeBord t;
    const std::array<int, 11> attendu = {9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 0};
    for (int d = 0; d <= 10; ++d) {
        t.setDegats(d);
        BOOST_CHECK_EQUAL(t.getDegats(), d);
        BOOST_CHECK_EQUAL(t.nbCartesADistribuer(), attendu[d]);
    }
}

BOOST_AUTO_TEST_CASE(GestionRegistresPoserRevelerMasquerEtBornes) {
    players::TableauDeBord t;

    // Hors bornes : aucun effet et retours surs
    BOOST_CHECK(!t.poserCarte(-1, carte(1)));
    BOOST_CHECK(!t.poserCarte(5, carte(1)));
    BOOST_CHECK(!t.getRegistre(-1).has_value());
    BOOST_CHECK(!t.getRegistre(5).has_value());
    BOOST_CHECK(!t.estVerrouille(-1));
    BOOST_CHECK(!t.estVerrouille(5));
    BOOST_CHECK(!t.estRevele(-1));
    BOOST_CHECK(!t.estRevele(5));
    t.revelerRegistre(-1);
    t.revelerRegistre(5);
    t.masquerRegistre(-1);
    t.masquerRegistre(5);

    // Reveler/masquer un registre vide n'a aucun effet
    t.revelerRegistre(2);
    BOOST_CHECK(!t.estRevele(2));
    t.masquerRegistre(2);
    BOOST_CHECK(!t.estRevele(2));

    // Pose sur les 5 registres et remplacement sur registre non verrouille
    for (int i = 0; i < 5; ++i) {
        BOOST_CHECK(t.poserCarte(i, carte(10 + i, 100 + i * 10, true)));
        BOOST_REQUIRE(t.getRegistre(i).has_value());
        BOOST_CHECK_EQUAL(t.getRegistre(i)->id, 10 + i);
        BOOST_CHECK(!t.estRevele(i));
    }

    BOOST_CHECK(t.poserCarte(2, carte(99, 800, true)));
    BOOST_CHECK_EQUAL(t.getRegistre(2)->id, 99);
    BOOST_CHECK_EQUAL(t.getRegistre(2)->vitesse, 800);

    // Revelation et masquage
    t.revelerRegistre(2);
    BOOST_CHECK(t.estRevele(2));
    BOOST_CHECK(!t.getRegistre(2)->estCachee);
    t.masquerRegistre(2);
    BOOST_CHECK(!t.estRevele(2));
    BOOST_CHECK(t.getRegistre(2)->estCachee);
}

BOOST_AUTO_TEST_CASE(AjouterDegatsVerrouillageProgressifEtRevelationForcee) {
    players::TableauDeBord t;
    for (int i = 0; i < 5; ++i) {
        t.poserCarte(i, carte(1 + i, 500, true));
    }

    // 0 -> 4 degats : aucun verrou
    BOOST_CHECK(t.ajouterDegats(0).empty());
    BOOST_CHECK(t.ajouterDegats(4).empty());
    BOOST_CHECK_EQUAL(t.getDegats(), 4);
    for (int i = 0; i < 5; ++i) {
        BOOST_CHECK(!t.estVerrouille(i));
        BOOST_CHECK(!t.estRevele(i));
    }

    // +1 -> 5 degats : verrouille registre 4 et le revele
    auto v5 = t.ajouterDegats(1);
    BOOST_REQUIRE_EQUAL(v5.size(), 1u);
    BOOST_CHECK_EQUAL(v5[0], 4);
    BOOST_CHECK(t.estVerrouille(4));
    BOOST_CHECK(t.estRevele(4));
    BOOST_CHECK(!t.estVerrouille(3));
    BOOST_CHECK(!t.poserCarte(4, carte(999))); // refuse sur registre verrouille
    BOOST_CHECK_EQUAL(t.getRegistre(4)->id, 5);

    // +2 -> 7 degats : nouveaux verrous = 3 puis 2
    auto v7 = t.ajouterDegats(2);
    BOOST_REQUIRE_EQUAL(v7.size(), 2u);
    BOOST_CHECK_EQUAL(v7[0], 3);
    BOOST_CHECK_EQUAL(v7[1], 2);
    BOOST_CHECK(t.estRevele(3));
    BOOST_CHECK(t.estRevele(2));
    BOOST_CHECK(!t.estVerrouille(1));

    // +5 -> plafonne a 10 degats : nouveaux verrous = 1 puis 0
    auto v10 = t.ajouterDegats(5);
    BOOST_CHECK_EQUAL(t.getDegats(), 10);
    BOOST_REQUIRE_EQUAL(v10.size(), 2u);
    BOOST_CHECK_EQUAL(v10[0], 1);
    BOOST_CHECK_EQUAL(v10[1], 0);
    for (int i = 0; i < 5; ++i) {
        BOOST_CHECK(t.estVerrouille(i));
        BOOST_CHECK(t.estRevele(i));
        BOOST_CHECK(!t.poserCarte(i, carte(888)));
    }

    // Verrouiller des registres vides ne doit pas planter ni creer de carte
    players::TableauDeBord vide;
    auto vv = vide.ajouterDegats(6);
    BOOST_REQUIRE_EQUAL(vv.size(), 2u);
    BOOST_CHECK(vide.estVerrouille(4));
    BOOST_CHECK(vide.estVerrouille(3));
    BOOST_CHECK(!vide.getRegistre(4).has_value());
    BOOST_CHECK(!vide.estRevele(4));
}

BOOST_AUTO_TEST_CASE(ReparerDegatsDeverrouillageEtCartesLiberees) {
    players::TableauDeBord t;
    for (int i = 0; i < 5; ++i) {
        t.poserCarte(i, carte(20 + i, 300, true));
    }
    t.ajouterDegats(10); // 5 verrous

    // 10 -> 9 : toujours 5 verrous, aucune carte liberee
    auto l9 = t.reparerDegats();
    BOOST_CHECK_EQUAL(t.getDegats(), 9);
    BOOST_CHECK(l9.empty());
    BOOST_CHECK(t.estVerrouille(0));

    // 9 -> 8 : libere registre 0 (cachee et retire)
    auto l8 = t.reparerDegats();
    BOOST_CHECK_EQUAL(t.getDegats(), 8);
    BOOST_REQUIRE_EQUAL(l8.size(), 1u);
    BOOST_CHECK_EQUAL(l8[0].id, 20);
    BOOST_CHECK(l8[0].estCachee);
    BOOST_CHECK(!t.estVerrouille(0));
    BOOST_CHECK(!t.getRegistre(0).has_value());
    BOOST_CHECK(t.estVerrouille(1));

    // 8 -> 7 -> 6 -> 5 -> 4 : libere 1, 2, 3, 4 dans cet ordre
    for (int reg = 1; reg <= 4; ++reg) {
        auto lib = t.reparerDegats();
        BOOST_REQUIRE_EQUAL(lib.size(), 1u);
        BOOST_CHECK_EQUAL(lib[0].id, 20 + reg);
        BOOST_CHECK(lib[0].estCachee);
        BOOST_CHECK(!t.estVerrouille(reg));
        BOOST_CHECK(!t.getRegistre(reg).has_value());
    }
    BOOST_CHECK_EQUAL(t.getDegats(), 4);

    // 4 -> 0 et plancher a 0
    for (int i = 0; i < 6; ++i) {
        BOOST_CHECK(t.reparerDegats().empty());
    }
    BOOST_CHECK_EQUAL(t.getDegats(), 0);
}

BOOST_AUTO_TEST_CASE(EffacerNonVerrouillesViderTousEtSetDegats) {
    players::TableauDeBord t;
    for (int i = 0; i < 5; ++i) {
        t.poserCarte(i, carte(30 + i, 400, true));
    }
    t.revelerRegistre(0);
    t.ajouterDegats(6); // verrous sur 4 et 3 (reveles)

    // effacerNonVerrouilles retire 0, 1, 2 (remis estCachee=true) et garde 3, 4
    auto eff = t.effacerNonVerrouilles();
    BOOST_REQUIRE_EQUAL(eff.size(), 3u);
    for (int i = 0; i < 3; ++i) {
        BOOST_CHECK_EQUAL(eff[i].id, 30 + i);
        BOOST_CHECK(eff[i].estCachee);
        BOOST_CHECK(!t.getRegistre(i).has_value());
    }
    BOOST_CHECK(t.getRegistre(3).has_value());
    BOOST_CHECK(t.getRegistre(4).has_value());
    BOOST_CHECK(t.estRevele(3));
    BOOST_CHECK(t.estRevele(4));

    // setDegats borne [0, 10] et met a jour verrous + estCachee
    t.setDegats(99);
    BOOST_CHECK_EQUAL(t.getDegats(), 10);
    BOOST_CHECK(t.estVerrouille(0));
    BOOST_CHECK(t.estVerrouille(4));

    t.setDegats(5); // seul registre 4 reste verrouille ; registre 3 redevient cache
    BOOST_CHECK_EQUAL(t.getDegats(), 5);
    BOOST_CHECK(t.estVerrouille(4));
    BOOST_CHECK(t.estRevele(4));
    BOOST_CHECK(!t.estVerrouille(3));
    BOOST_CHECK(!t.estRevele(3));
    BOOST_CHECK(t.getRegistre(3)->estCachee);

    t.setDegats(-5);
    BOOST_CHECK_EQUAL(t.getDegats(), 0);
    BOOST_CHECK(!t.estVerrouille(4));
    BOOST_CHECK(!t.estRevele(4));

    // viderTousRegistres retire et deverrouille tout
    t.setDegats(7);
    auto tout = t.viderTousRegistres();
    BOOST_REQUIRE_EQUAL(tout.size(), 2u);
    BOOST_CHECK_EQUAL(tout[0].id, 33);
    BOOST_CHECK(tout[0].estCachee);
    BOOST_CHECK_EQUAL(tout[1].id, 34);
    BOOST_CHECK(tout[1].estCachee);
    for (int i = 0; i < 5; ++i) {
        BOOST_CHECK(!t.estVerrouille(i));
        BOOST_CHECK(!t.getRegistre(i).has_value());
    }
}

BOOST_AUTO_TEST_CASE(ViesEtElimination) {
    players::TableauDeBord t(2);
    BOOST_CHECK_EQUAL(t.getVies(), 2);
    BOOST_CHECK(!t.estElimine());

    t.perdreUneVie();
    BOOST_CHECK_EQUAL(t.getVies(), 1);
    BOOST_CHECK(!t.estElimine());

    t.perdreUneVie();
    BOOST_CHECK_EQUAL(t.getVies(), 0);
    BOOST_CHECK(t.estElimine());

    // Ne descend jamais sous 0
    t.perdreUneVie();
    BOOST_CHECK_EQUAL(t.getVies(), 0);
    BOOST_CHECK(t.estElimine());
}

BOOST_AUTO_TEST_SUITE_END()
