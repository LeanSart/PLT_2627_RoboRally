#include <boost/test/unit_test.hpp>

#include "../../../src/shared/players/PaquetCartes.h"
#include "../../../src/shared/players/CarteProgramme.h"
#include "../../../src/shared/players/TypeMouvement.h"

#include <set>
#include <vector>

namespace {

std::vector<players::CarteProgramme> makeCartes(int n) {
    std::vector<players::CarteProgramme> res;
    res.reserve(n);
    for (int i = 1; i <= n; ++i) {
        res.push_back({
            i,
            static_cast<players::TypeMouvement>(i % 7),
            i * 10,
            true
        });
    }
    return res;
}

std::set<int> extraireIds(const std::vector<players::CarteProgramme>& cartes) {
    std::set<int> ids;
    for (const auto& c : cartes) {
        ids.insert(c.id);
    }
    return ids;
}

} // namespace

BOOST_AUTO_TEST_SUITE(PaquetCartesUnitSuite)

BOOST_AUTO_TEST_CASE(EtatInitialEtPiocheVide) {
    players::PaquetCartes<players::CarteProgramme> paquet;

    BOOST_CHECK(paquet.estVide());
    BOOST_CHECK_EQUAL(paquet.taillePioche(), 0u);
    BOOST_CHECK_EQUAL(paquet.tailleDefausse(), 0u);
    BOOST_CHECK(paquet.getPioche().empty());
    BOOST_CHECK(paquet.getDefausse().empty());

    // Piocher dans un paquet vide renvoie une carte par defaut (id 0)
    auto c = paquet.piocherUne();
    BOOST_CHECK_EQUAL(c.id, 0);
    BOOST_CHECK_EQUAL(c.vitesse, 0);
    BOOST_CHECK(!c.estCachee);
    BOOST_CHECK(paquet.estVide());
}

BOOST_AUTO_TEST_CASE(InitialiserVideDefausseEtConserveToutesLesCartes) {
    players::PaquetCartes<players::CarteProgramme> paquet;
    paquet.defausser({999, players::TypeMouvement::DEMI_TOUR, 10, true});
    BOOST_CHECK_EQUAL(paquet.tailleDefausse(), 1u);
    BOOST_CHECK(!paquet.estVide());

    const auto source = makeCartes(20);
    const auto idsAttendus = extraireIds(source);

    paquet.initialiser(source);
    BOOST_CHECK(!paquet.estVide());
    BOOST_CHECK_EQUAL(paquet.taillePioche(), 20u);
    BOOST_CHECK_EQUAL(paquet.tailleDefausse(), 0u);
    BOOST_CHECK_EQUAL(paquet.getPioche().size(), 20u);
    BOOST_CHECK(paquet.getDefausse().empty());
    BOOST_CHECK(extraireIds(paquet.getPioche()) == idsAttendus);

    // Reinitialiser avec un vecteur vide remet le paquet a vide
    paquet.initialiser({});
    BOOST_CHECK(paquet.estVide());
    BOOST_CHECK_EQUAL(paquet.taillePioche(), 0u);
    BOOST_CHECK_EQUAL(paquet.tailleDefausse(), 0u);
}

BOOST_AUTO_TEST_CASE(MelangerSurCasLimitesEtPreservationDefausse) {
    players::PaquetCartes<players::CarteProgramme> paquet;

    // Cas vide et 1 carte
    paquet.melanger();
    BOOST_CHECK(paquet.estVide());

    paquet.initialiser({{7, players::TypeMouvement::AVANCER_1_CASE, 500, true}});
    paquet.melanger();
    BOOST_REQUIRE_EQUAL(paquet.taillePioche(), 1u);
    BOOST_CHECK_EQUAL(paquet.getPioche()[0].id, 7);

    // Melange de 15 cartes avec une defausse non vide : la defausse reste intacte
    paquet.setCartes(makeCartes(15), {{101, players::TypeMouvement::DEMI_TOUR, 10, true},
                                      {102, players::TypeMouvement::RECULER_1_CASE, 430, true}});
    const auto idsPioche = extraireIds(paquet.getPioche());
    paquet.melanger();
    BOOST_CHECK_EQUAL(paquet.taillePioche(), 15u);
    BOOST_CHECK(extraireIds(paquet.getPioche()) == idsPioche);
    BOOST_REQUIRE_EQUAL(paquet.tailleDefausse(), 2u);
    BOOST_CHECK_EQUAL(paquet.getDefausse()[0].id, 101);
    BOOST_CHECK_EQUAL(paquet.getDefausse()[1].id, 102);
}

BOOST_AUTO_TEST_CASE(SetCartesOrdreExactDePiocheEtDefausse) {
    players::PaquetCartes<players::CarteProgramme> paquet;
    paquet.setCartes(
        {
            {1, players::TypeMouvement::DEMI_TOUR, 10, true},
            {2, players::TypeMouvement::AVANCER_1_CASE, 500, true},
            {3, players::TypeMouvement::AVANCER_3_CASES, 800, true}
        },
        {
            {10, players::TypeMouvement::TOURNER_A_GAUCHE, 90, true}
        }
    );

    BOOST_CHECK_EQUAL(paquet.taillePioche(), 3u);
    BOOST_CHECK_EQUAL(paquet.tailleDefausse(), 1u);
    BOOST_CHECK(!paquet.estVide());

    // piocherUne() depile la fin du vecteur (LIFO)
    BOOST_CHECK_EQUAL(paquet.piocherUne().id, 3);
    BOOST_CHECK_EQUAL(paquet.piocherUne().id, 2);
    BOOST_CHECK_EQUAL(paquet.piocherUne().id, 1);
    BOOST_CHECK_EQUAL(paquet.taillePioche(), 0u);
    BOOST_CHECK(!paquet.estVide()); // il reste la carte 10 en defausse

    // Declenche le recyclage automatique de la defausse
    auto recyclee = paquet.piocherUne();
    BOOST_CHECK_EQUAL(recyclee.id, 10);
    BOOST_CHECK_EQUAL(paquet.taillePioche(), 0u);
    BOOST_CHECK_EQUAL(paquet.tailleDefausse(), 0u);
    BOOST_CHECK(paquet.estVide());
}

BOOST_AUTO_TEST_CASE(CyclesCompletsPiocheDefausseRecyclage84Cartes) {
    players::PaquetCartes<players::CarteProgramme> paquet;
    const auto deckInitial = makeCartes(84);
    const auto idsAttendus = extraireIds(deckInitial);

    paquet.initialiser(deckInitial);

    // 3 cycles complets : chaque carte est piochee exactement une fois par cycle
    for (int cycle = 0; cycle < 3; ++cycle) {
        std::set<int> idsPioches;
        for (int i = 0; i < 84; ++i) {
            auto c = paquet.piocherUne();
            BOOST_CHECK_GT(c.id, 0);
            BOOST_CHECK(idsPioches.insert(c.id).second); // pas de doublon
            paquet.defausser(c);
            BOOST_CHECK_EQUAL(paquet.taillePioche() + paquet.tailleDefausse(), 84u);
        }
        BOOST_CHECK(idsPioches == idsAttendus);
        BOOST_CHECK_EQUAL(paquet.taillePioche(), 0u);
        BOOST_CHECK_EQUAL(paquet.tailleDefausse(), 84u);
        BOOST_CHECK(!paquet.estVide());
    }

    // Une 85e pioche recycle les 84 cartes de la defausse : 83 en pioche, 0 en defausse
    auto sup = paquet.piocherUne();
    BOOST_CHECK(idsAttendus.count(sup.id) == 1u);
    BOOST_CHECK_EQUAL(paquet.taillePioche(), 83u);
    BOOST_CHECK_EQUAL(paquet.tailleDefausse(), 0u);
}

BOOST_AUTO_TEST_SUITE_END()
