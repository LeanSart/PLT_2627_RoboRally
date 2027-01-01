#include <boost/test/unit_test.hpp>

#include "../../../src/shared/players/Joueur.h"
#include "../../../src/shared/players/TableauDeBord.h"
#include "../../../src/shared/players/CarteProgramme.h"
#include "../../../src/shared/players/TypeMouvement.h"
#include "../../../src/shared/board/Robot.h"
#include "../../../src/shared/board/Plateau.h"

#include <array>
#include <vector>

namespace {

std::vector<players::CarteProgramme> makeMain(int n) {
    std::vector<players::CarteProgramme> m;
    for (int i = 1; i <= n; ++i) {
        m.push_back({i, players::TypeMouvement::AVANCER_1_CASE, 490 + i * 10, true});
    }
    return m;
}

} // namespace

BOOST_AUTO_TEST_SUITE(JoueurUnitSuite)

BOOST_AUTO_TEST_CASE(ConstructeurGettersSettersEtFlags) {
    players::TableauDeBord t(3);
    board::Robot r(2, {4, 14}, board::Orientation::NORD);
    players::Joueur j(t, r);

    // Valeurs initiales derivees du robot
    BOOST_CHECK_EQUAL(j.getId(), 2);
    BOOST_CHECK_EQUAL(j.getName(), "Joueur 2");
    BOOST_CHECK_EQUAL(j.getQuaiDepart(), 2);
    BOOST_CHECK_EQUAL(j.getRobot().getIdJoueur(), 2);
    BOOST_CHECK_EQUAL(j.getRobot().getPosition().PosX, 4);
    BOOST_CHECK_EQUAL(j.getRobot().getPosition().PosY, 14);
    BOOST_CHECK_EQUAL(j.getTableau().getVies(), 3);
    BOOST_CHECK(j.getMain().empty());
    BOOST_CHECK_EQUAL(j.getDernierDrapeauTouche(), 0);
    BOOST_CHECK(!j.aValideProgrammation);
    BOOST_CHECK(!j.aReponduMaintienHorsTension);
    BOOST_CHECK(!j.aDeclareHorsTension);
    BOOST_CHECK(!j.enAttenteRespawn);
    BOOST_CHECK(!j.estIA());
    BOOST_CHECK(!j.choisirHorsTension());
    BOOST_CHECK(!j.choisirMaintienHorsTension());

    // Modifications via setters
    j.setId(42);
    j.setName("Alice");
    j.setQuaiDepart(7);
    j.setDernierDrapeauTouche(2);
    j.setMain(makeMain(5));
    board::Robot r2(42, {8, 3}, board::Orientation::EST);
    j.setRobot(r2);

    BOOST_CHECK_EQUAL(j.getId(), 42);
    BOOST_CHECK_EQUAL(j.getName(), "Alice");
    BOOST_CHECK_EQUAL(j.getQuaiDepart(), 7);
    BOOST_CHECK_EQUAL(j.getDernierDrapeauTouche(), 2);
    BOOST_CHECK_EQUAL(j.getMain().size(), 5u);
    BOOST_CHECK_EQUAL(j.getRobot().getPosition().PosX, 8);
    BOOST_CHECK_EQUAL(j.getRobot().getPosition().PosY, 3);
    BOOST_CHECK_EQUAL(j.getRobot().getDirection(), board::Orientation::EST);
}

BOOST_AUTO_TEST_CASE(PeutProgrammerEtElimination) {
    players::Joueur j(players::TableauDeBord(1), board::Robot(1, {0, 0}, board::Orientation::NORD));

    // Vivant & actif -> peut programmer
    BOOST_CHECK(!j.estElimine());
    BOOST_CHECK(j.peutProgrammer());

    // Vivant & hors tension -> ne peut pas programmer
    auto t = j.getTableau();
    t.horsTensionActif = true;
    j.setTableau(t);
    BOOST_CHECK(!j.estElimine());
    BOOST_CHECK(!j.peutProgrammer());

    // Elimine & actif -> ne peut pas programmer
    t.horsTensionActif = false;
    t.perdreUneVie();
    j.setTableau(t);
    BOOST_CHECK(j.estElimine());
    BOOST_CHECK(!j.peutProgrammer());

    // Elimine & hors tension -> ne peut pas programmer
    t.horsTensionActif = true;
    j.setTableau(t);
    BOOST_CHECK(j.estElimine());
    BOOST_CHECK(!j.peutProgrammer());
}

BOOST_AUTO_TEST_CASE(ChoisirProgrammationAvecVerrousEtMainsCourtes) {
    board::Plateau plateau;
    players::Joueur j(players::TableauDeBord(3), board::Robot(1, {0, 0}, board::Orientation::NORD));

    // Main vide
    auto pVide = j.choisirProgrammation(plateau);
    for (int v : pVide) BOOST_CHECK_EQUAL(v, -1);

    // Main de 9 cartes, 0 verrou -> {0, 1, 2, 3, 4}
    j.setMain(makeMain(9));
    auto pNormal = j.choisirProgrammation(plateau);
    const std::array<int, 5> attNormal = {0, 1, 2, 3, 4};
    for (int i = 0; i < 5; ++i) BOOST_CHECK_EQUAL(pNormal[i], attNormal[i]);

    // 6 degats (registres 3 et 4 verrouilles) -> {0, 1, 2, -1, -1}
    auto t = j.getTableau();
    t.setDegats(6);
    j.setTableau(t);
    j.setMain(makeMain(3));
    auto pLock = j.choisirProgrammation(plateau);
    const std::array<int, 5> attLock = {0, 1, 2, -1, -1};
    for (int i = 0; i < 5; ++i) BOOST_CHECK_EQUAL(pLock[i], attLock[i]);

    // Main plus petite que le nombre de registres libres (2 cartes, 3 libres)
    j.setMain(makeMain(2));
    auto pCourte = j.choisirProgrammation(plateau);
    const std::array<int, 5> attCourte = {0, 1, -1, -1, -1};
    for (int i = 0; i < 5; ++i) BOOST_CHECK_EQUAL(pCourte[i], attCourte[i]);

    // Tous les registres verrouilles (9 degats) -> {-1, -1, -1, -1, -1}
    t.setDegats(9);
    j.setTableau(t);
    j.setMain(makeMain(5));
    auto pFull = j.choisirProgrammation(plateau);
    for (int v : pFull) BOOST_CHECK_EQUAL(v, -1);
}

BOOST_AUTO_TEST_CASE(CloneIndependant) {
    players::Joueur original(players::TableauDeBord(3), board::Robot(1, {2, 3}, board::Orientation::NORD));
    original.setName("Bob");
    original.setMain(makeMain(4));
    original.setDernierDrapeauTouche(1);

    auto copie = original.clone();
    BOOST_REQUIRE(copie != nullptr);
    BOOST_CHECK(copie.get() != &original);
    BOOST_CHECK_EQUAL(copie->getId(), 1);
    BOOST_CHECK_EQUAL(copie->getName(), "Bob");
    BOOST_CHECK_EQUAL(copie->getMain().size(), 4u);
    BOOST_CHECK_EQUAL(copie->getDernierDrapeauTouche(), 1);
    BOOST_CHECK(!copie->estIA());

    // Modifier la copie ne doit pas affecter l'original
    copie->setName("Charlie");
    copie->setDernierDrapeauTouche(3);
    copie->setMain({});
    auto rCopie = copie->getRobot();
    rCopie.setPosition({9, 9});
    copie->setRobot(rCopie);

    BOOST_CHECK_EQUAL(original.getName(), "Bob");
    BOOST_CHECK_EQUAL(original.getDernierDrapeauTouche(), 1);
    BOOST_CHECK_EQUAL(original.getMain().size(), 4u);
    BOOST_CHECK_EQUAL(original.getRobot().getPosition().PosX, 2);
}

BOOST_AUTO_TEST_SUITE_END()
