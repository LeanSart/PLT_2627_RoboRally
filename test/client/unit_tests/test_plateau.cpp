#include <boost/test/unit_test.hpp>

#include "../../../src/client/board/Plateau.h"
#include "../../../src/client/board/Case_Plateau.h"
#include "../../../src/client/board/Position.h"
#include "../../../src/client/board/Drapeau.h"
#include "../../../src/client/board/TypeCase.h"
#include "../../../src/client/board/Orientation.h"

#include <array>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

const std::string kCellTestBoard = "test/client/test_boards/CellTest.json";
const std::string kDockingTestBoard = "test/client/test_boards/Docking_Bay_Test.json";

struct TempJsonFile {
    std::string path;
    TempJsonFile(const std::string& p, const std::string& content) : path(p) {
        std::ofstream ofs(path);
        ofs << content;
    }
    ~TempJsonFile() {
        std::remove(path.c_str());
    }
};

board::Orientation rotateOrient(board::Orientation o, board::Orientation boardOrient) {
    return static_cast<board::Orientation>((static_cast<int>(o) + static_cast<int>(boardOrient)) % 4);
}

bool contientPosition(const std::vector<board::Position>& list, int x, int y) {
    for (const auto& p : list) {
        if (p.PosX == x && p.PosY == y) return true;
    }
    return false;
}

} // namespace

BOOST_AUTO_TEST_SUITE(PlateauUnitSuite)

BOOST_AUTO_TEST_CASE(ConstructeurParDefaut) {
    board::Plateau p;
    BOOST_CHECK_EQUAL(p.getLargeur(), 12);
    BOOST_CHECK_EQUAL(p.getHauteur(), 12);
    BOOST_CHECK_EQUAL(p.getOrientation(), board::Orientation::NORD);
    BOOST_CHECK_EQUAL(p.getDockingBay(), "");
    BOOST_CHECK_EQUAL(p.nom, "");
    BOOST_CHECK(p.Drapeaux.empty());
    BOOST_REQUIRE_EQUAL(p.Grille.size(), 12u);
    for (const auto& row : p.Grille) {
        BOOST_REQUIRE_EQUAL(row.size(), 12u);
        for (const auto& cell : row) {
            BOOST_CHECK(cell.getElements().empty());
        }
    }
}

BOOST_AUTO_TEST_CASE(LimitesEtGetCase) {
    board::Plateau p;

    BOOST_CHECK(p.estDansLimites({0, 0}));
    BOOST_CHECK(p.estDansLimites({11, 11}));
    BOOST_CHECK(p.estDansLimites({5, 6}));
    BOOST_CHECK(!p.estDansLimites({-1, 0}));
    BOOST_CHECK(!p.estDansLimites({0, -1}));
    BOOST_CHECK(!p.estDansLimites({-5, -5}));
    BOOST_CHECK(!p.estDansLimites({12, 0}));
    BOOST_CHECK(!p.estDansLimites({0, 12}));

    // Verifie l'indexation ligne/colonne : Grille[y][x]
    p.Grille[7][2].ajouterElement(board::TypeCase::WELL, board::Orientation::NORD);
    BOOST_CHECK(p.getCase({2, 7}).estPuits());
    BOOST_CHECK(!p.getCase({7, 2}).estPuits());

    BOOST_CHECK_NO_THROW(p.getCase({0, 0}));
    BOOST_CHECK_NO_THROW(p.getCase({11, 11}));
    BOOST_CHECK_THROW(p.getCase({-1, 0}), std::out_of_range);
    BOOST_CHECK_THROW(p.getCase({0, -1}), std::out_of_range);
    BOOST_CHECK_THROW(p.getCase({12, 0}), std::out_of_range);
    BOOST_CHECK_THROW(p.getCase({0, 12}), std::out_of_range);
}

BOOST_AUTO_TEST_CASE(PassageBloqueToutesDirectionsEtBords) {
    board::Plateau p;

    // Sans mur, aucun passage bloque (y compris au bord du plateau)
    BOOST_CHECK(!p.passageBloque({5, 5}, board::Orientation::NORD));
    BOOST_CHECK(!p.passageBloque({5, 5}, board::Orientation::EST));
    BOOST_CHECK(!p.passageBloque({5, 5}, board::Orientation::SUD));
    BOOST_CHECK(!p.passageBloque({5, 5}, board::Orientation::OUEST));
    BOOST_CHECK(!p.passageBloque({0, 0}, board::Orientation::NORD));
    BOOST_CHECK(!p.passageBloque({0, 0}, board::Orientation::OUEST));
    BOOST_CHECK(!p.passageBloque({11, 11}, board::Orientation::SUD));
    BOOST_CHECK(!p.passageBloque({11, 11}, board::Orientation::EST));

    // Un element non-mur oriente ne bloque pas le passage
    p.Grille[5][5].ajouterElement(board::TypeCase::LASER_TRIPLE, board::Orientation::EST);
    p.Grille[5][5].ajouterElement(board::TypeCase::CONV_SIMPLE_STRAIGHT, board::Orientation::NORD);
    BOOST_CHECK(!p.passageBloque({5, 5}, board::Orientation::EST));
    BOOST_CHECK(!p.passageBloque({5, 5}, board::Orientation::NORD));

    // Mur sur (3,3) a l'EST : bloque (3,3)->EST et (4,3)->OUEST
    p.Grille[3][3].ajouterElement(board::TypeCase::MUR, board::Orientation::EST);
    BOOST_CHECK(p.passageBloque({3, 3}, board::Orientation::EST));
    BOOST_CHECK(p.passageBloque({4, 3}, board::Orientation::OUEST));
    BOOST_CHECK(!p.passageBloque({3, 3}, board::Orientation::NORD));
    BOOST_CHECK(!p.passageBloque({4, 3}, board::Orientation::EST));

    // Mur sur (6,6) au SUD : bloque (6,6)->SUD et (6,7)->NORD
    p.Grille[6][6].ajouterElement(board::TypeCase::MUR, board::Orientation::SUD);
    BOOST_CHECK(p.passageBloque({6, 6}, board::Orientation::SUD));
    BOOST_CHECK(p.passageBloque({6, 7}, board::Orientation::NORD));

    // Mur sur (6,6) au NORD : bloque (6,6)->NORD et (6,5)->SUD
    p.Grille[6][6].ajouterElement(board::TypeCase::MUR, board::Orientation::NORD);
    BOOST_CHECK(p.passageBloque({6, 6}, board::Orientation::NORD));
    BOOST_CHECK(p.passageBloque({6, 5}, board::Orientation::SUD));

    // Mur sur (6,6) a l'OUEST : bloque (6,6)->OUEST et (5,6)->EST
    p.Grille[6][6].ajouterElement(board::TypeCase::MUR, board::Orientation::OUEST);
    BOOST_CHECK(p.passageBloque({6, 6}, board::Orientation::OUEST));
    BOOST_CHECK(p.passageBloque({5, 6}, board::Orientation::EST));

    // Double mur des deux cotes d'une frontiere
    p.Grille[6][7].ajouterElement(board::TypeCase::MUR, board::Orientation::OUEST);
    BOOST_CHECK(p.passageBloque({6, 6}, board::Orientation::EST));
    BOOST_CHECK(p.passageBloque({7, 6}, board::Orientation::OUEST));

    // Mur sur la bordure du plateau
    p.Grille[0][0].ajouterElement(board::TypeCase::MUR, board::Orientation::OUEST);
    BOOST_CHECK(p.passageBloque({0, 0}, board::Orientation::OUEST));
    // Depart juste hors plateau vers une case muree a l'entree
    BOOST_CHECK(p.passageBloque({-1, 0}, board::Orientation::EST));
    BOOST_CHECK(!p.passageBloque({-1, 1}, board::Orientation::EST));
}

BOOST_AUTO_TEST_CASE(CasesAdjacentesValides) {
    board::Plateau p;

    // Coins : 3 voisines
    BOOST_CHECK_EQUAL(p.getCaseAdjacentesValides({0, 0}).size(), 3u);
    BOOST_CHECK_EQUAL(p.getCaseAdjacentesValides({11, 0}).size(), 3u);
    BOOST_CHECK_EQUAL(p.getCaseAdjacentesValides({0, 11}).size(), 3u);
    BOOST_CHECK_EQUAL(p.getCaseAdjacentesValides({11, 11}).size(), 3u);

    // Bords (hors coins) : 5 voisines
    BOOST_CHECK_EQUAL(p.getCaseAdjacentesValides({5, 0}).size(), 5u);
    BOOST_CHECK_EQUAL(p.getCaseAdjacentesValides({0, 5}).size(), 5u);
    BOOST_CHECK_EQUAL(p.getCaseAdjacentesValides({11, 5}).size(), 5u);
    BOOST_CHECK_EQUAL(p.getCaseAdjacentesValides({5, 11}).size(), 5u);

    // Centre : 8 voisines et n'inclut pas le centre lui-meme
    auto adjCentre = p.getCaseAdjacentesValides({5, 5});
    BOOST_CHECK_EQUAL(adjCentre.size(), 8u);
    BOOST_CHECK(!contientPosition(adjCentre, 5, 5));

    // Un mur ne filtre pas les cases adjacentes valides (seuls limites et puits comptent)
    p.Grille[5][4].ajouterElement(board::TypeCase::MUR, board::Orientation::EST);
    BOOST_CHECK_EQUAL(p.getCaseAdjacentesValides({5, 5}).size(), 8u);

    // Un puits adjacent en (4,5) est exclu
    p.Grille[5][4].ajouterElement(board::TypeCase::WELL, board::Orientation::NORD);
    adjCentre = p.getCaseAdjacentesValides({5, 5});
    BOOST_CHECK_EQUAL(adjCentre.size(), 7u);
    BOOST_CHECK(!contientPosition(adjCentre, 4, 5));

    // Centre lui-meme sur un puits : ses 8 voisines saines restent valides
    p.Grille[2][2].ajouterElement(board::TypeCase::WELL, board::Orientation::NORD);
    BOOST_CHECK_EQUAL(p.getCaseAdjacentesValides({2, 2}).size(), 8u);

    // Case entierement entouree de puits : 0 voisine valide
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) continue;
            p.Grille[9 + dy][9 + dx].ajouterElement(board::TypeCase::WELL, board::Orientation::NORD);
        }
    }
    BOOST_CHECK(p.getCaseAdjacentesValides({9, 9}).empty());
}

BOOST_AUTO_TEST_CASE(ChargementErreursFichiersEtJson) {
    board::Plateau p;

    // Fichiers inexistants
    BOOST_CHECK_THROW(
        p.loadPlateau("fichier_inexistant.json", board::Orientation::NORD, kDockingTestBoard),
        std::runtime_error
    );
    BOOST_CHECK_THROW(
        p.loadPlateau(kCellTestBoard, board::Orientation::NORD, "docking_inexistant.json"),
        std::runtime_error
    );

    // Syntaxe JSON invalide (plateau et docking bay)
    BOOST_CHECK_THROW(
        p.loadPlateau("test/client/test_boards/bad_syntax.json", board::Orientation::NORD, kDockingTestBoard),
        std::runtime_error
    );
    BOOST_CHECK_THROW(
        p.loadPlateau(kCellTestBoard, board::Orientation::NORD, "test/client/test_boards/bad_syntax.json"),
        std::runtime_error
    );

    // Champs manquants ou largeur incoherente
    BOOST_CHECK_THROW(
        p.loadPlateau("test/client/test_boards/missing_width.json", board::Orientation::NORD, kDockingTestBoard),
        std::invalid_argument
    );
    BOOST_CHECK_THROW(
        p.loadPlateau(kCellTestBoard, board::Orientation::NORD, "test/client/test_boards/missing_width.json"),
        std::invalid_argument
    );
    BOOST_CHECK_THROW(
        p.loadPlateau("test/client/test_boards/width_10.json", board::Orientation::NORD, kDockingTestBoard),
        std::invalid_argument
    );
    BOOST_CHECK_THROW(
        p.loadPlateau("test/client/test_boards/missing_height.json", board::Orientation::NORD, kDockingTestBoard),
        std::invalid_argument
    );
    BOOST_CHECK_THROW(
        p.loadPlateau(kCellTestBoard, board::Orientation::NORD, "test/client/test_boards/missing_height.json"),
        std::invalid_argument
    );
    BOOST_CHECK_THROW(
        p.loadPlateau("test/client/test_boards/missing_grid.json", board::Orientation::NORD, kDockingTestBoard),
        std::invalid_argument
    );
    BOOST_CHECK_THROW(
        p.loadPlateau(kCellTestBoard, board::Orientation::NORD, "test/client/test_boards/missing_grid.json"),
        std::invalid_argument
    );
    BOOST_CHECK_THROW(
        p.loadPlateau("test/client/test_boards/wrong_grid_size.json", board::Orientation::NORD, kDockingTestBoard),
        std::invalid_argument
    );

    // Champ "flags" manquant -> std::invalid_argument
    TempJsonFile missingFlags(
        "test/client/test_boards/tmp_missing_flags.json",
        R"({"name":"NoFlags","width":12,"height":1,"grid":"aE aE aE aE aE aE aE aE aE aE aE aE"})"
    );
    BOOST_CHECK_THROW(
        p.loadPlateau(missingFlags.path, board::Orientation::NORD, kDockingTestBoard),
        std::invalid_argument
    );
}

BOOST_AUTO_TEST_CASE(ChargementDecodageCompletDesSymbolesTypeCase) {
    board::Plateau p;
    p.loadPlateau(kCellTestBoard, board::Orientation::NORD, kDockingTestBoard);

    BOOST_CHECK_EQUAL(p.getLargeur(), 12);
    BOOST_CHECK_EQUAL(p.getHauteur(), 16);
    BOOST_CHECK_EQUAL(p.nom, "CellTest");
    BOOST_CHECK_EQUAL(p.getDockingBay(), "Docking_Bay_Test");
    BOOST_CHECK_EQUAL(p.getOrientation(), board::Orientation::NORD);

    const std::array<board::Orientation, 4> ordreOrient = {
        board::Orientation::EST,
        board::Orientation::NORD,
        board::Orientation::SUD,
        board::Orientation::OUEST
    };

    const std::array<board::TypeCase, 30> ordreTypes = {
        board::TypeCase::CASE_SIMPLE,                // a
        board::TypeCase::MUR,                        // b (prefixe aE_)
        board::TypeCase::REPAIR_SITE_SIMPLE,         // c
        board::TypeCase::REPAIR_SITE_DOUBLE,         // d
        board::TypeCase::CONV_SIMPLE_STRAIGHT,       // f
        board::TypeCase::CONV_SIMPLE_RIGHT,          // g
        board::TypeCase::CONV_SIMPLE_LEFT,           // h
        board::TypeCase::CONV_SIMPLE_STRAIGHT_RIGHT, // i
        board::TypeCase::CONV_SIMPLE_STRAIGHT_LEFT,  // j
        board::TypeCase::CONV_DOUBLE_STRAIGHT,       // k
        board::TypeCase::CONV_DOUBLE_RIGHT,          // l
        board::TypeCase::CONV_DOUBLE_LEFT,           // m
        board::TypeCase::CONV_DOUBLE_STRAIGHT_RIGHT, // o
        board::TypeCase::CONV_DOUBLE_STRAIGHT_LEFT,  // p
        board::TypeCase::GEAR_RIGHT,                 // q
        board::TypeCase::GEAR_LEFT,                  // r
        board::TypeCase::PUSHER_EVEN,                // t
        board::TypeCase::PUSHER_ODD,                 // u
        board::TypeCase::LASER_SIMPLE,               // v (prefixe aE_)
        board::TypeCase::LASER_DOUBLE,               // x
        board::TypeCase::LASER_TRIPLE,               // y
        board::TypeCase::WELL,                       // z
        board::TypeCase::START_DOCK_1,               // 1
        board::TypeCase::START_DOCK_2,               // 2
        board::TypeCase::START_DOCK_3,               // 3
        board::TypeCase::START_DOCK_4,               // 4
        board::TypeCase::START_DOCK_5,               // 5
        board::TypeCase::START_DOCK_6,               // 6
        board::TypeCase::START_DOCK_7,               // 7
        board::TypeCase::START_DOCK_8                // 8
    };

    // Verifie chaque symbole et chacune des 4 orientations encodees dans CellTest.json
    for (size_t t = 0; t < ordreTypes.size(); ++t) {
        const auto typeAttendu = ordreTypes[t];
        const bool aPrefixeCaseSimple = (typeAttendu == board::TypeCase::MUR ||
                                         typeAttendu == board::TypeCase::LASER_SIMPLE);
        for (size_t o = 0; o < ordreOrient.size(); ++o) {
            const int idx = static_cast<int>(t * 4 + o);
            const int x = idx % 12;
            const int y = idx / 12;
            const auto elems = p.getCase({x, y}).getElements();

            if (aPrefixeCaseSimple) {
                BOOST_REQUIRE_EQUAL(elems.size(), 2u);
                BOOST_CHECK_EQUAL(elems[0].type, board::TypeCase::CASE_SIMPLE);
                BOOST_CHECK_EQUAL(elems[0].orientation, board::Orientation::EST);
                BOOST_CHECK_EQUAL(elems[1].type, typeAttendu);
                BOOST_CHECK_EQUAL(elems[1].orientation, ordreOrient[o]);
            } else {
                BOOST_REQUIRE_EQUAL(elems.size(), 1u);
                BOOST_CHECK_EQUAL(elems[0].type, typeAttendu);
                BOOST_CHECK_EQUAL(elems[0].orientation, ordreOrient[o]);
            }
        }
    }

    // Limites apres chargement 12x16
    BOOST_CHECK(p.estDansLimites({0, 15}));
    BOOST_CHECK(p.estDansLimites({11, 15}));
    BOOST_CHECK(!p.estDansLimites({0, 16}));
    BOOST_CHECK(!p.estDansLimites({12, 15}));
    BOOST_CHECK_EQUAL(p.getCaseAdjacentesValides({5, 12}).size(), 8u);
    BOOST_CHECK_EQUAL(p.getCaseAdjacentesValides({0, 15}).size(), 3u);
}

BOOST_AUTO_TEST_CASE(ChargementRotationsDrapeauxEtInvarianceDockingBay) {
    struct CasOrientation {
        board::Orientation orient;
        board::Position cellRepair; // cW etait en (11, 0) a NORD
        board::Position cellConv;   // fE etait en (4, 1) a NORD
        std::array<board::Position, 3> flags;
    };

    // CellTest.json a flags = [[12,10],[12,11],[12,12]] -> 0-indexed (11,9), (11,10), (11,11)
    const std::array<CasOrientation, 4> cas = {{
        {board::Orientation::NORD,  {11, 0},  {4, 1},  {{{11, 9}, {11, 10}, {11, 11}}}},
        {board::Orientation::EST,   {11, 11}, {10, 4}, {{{2, 11}, {1, 11},  {0, 11}}}},
        {board::Orientation::SUD,   {0, 11},  {7, 10}, {{{0, 2},  {0, 1},   {0, 0}}}},
        {board::Orientation::OUEST, {0, 0},   {1, 7},  {{{9, 0},  {10, 0},  {11, 0}}}}
    }};

    board::Plateau p;
    for (const auto& c : cas) {
        p.loadPlateau(kCellTestBoard, c.orient, kDockingTestBoard);
        BOOST_CHECK_EQUAL(p.getOrientation(), c.orient);

        // Position et orientation d'un site de reparation (cW)
        const auto elemsRep = p.getCase(c.cellRepair).getElements();
        BOOST_REQUIRE_EQUAL(elemsRep.size(), 1u);
        BOOST_CHECK_EQUAL(elemsRep[0].type, board::TypeCase::REPAIR_SITE_SIMPLE);
        BOOST_CHECK_EQUAL(elemsRep[0].orientation, rotateOrient(board::Orientation::OUEST, c.orient));

        // Position et orientation d'un tapis (fE)
        const auto elemsConv = p.getCase(c.cellConv).getElements();
        BOOST_REQUIRE_EQUAL(elemsConv.size(), 1u);
        BOOST_CHECK_EQUAL(elemsConv[0].type, board::TypeCase::CONV_SIMPLE_STRAIGHT);
        BOOST_CHECK_EQUAL(elemsConv[0].orientation, rotateOrient(board::Orientation::EST, c.orient));

        // Rotation des drapeaux et IDs sequentiels 1..3
        BOOST_REQUIRE_EQUAL(p.Drapeaux.size(), 3u);
        for (size_t i = 0; i < 3; ++i) {
            BOOST_CHECK_EQUAL(p.Drapeaux[i].id, static_cast<int>(i + 1));
            BOOST_CHECK_EQUAL(p.Drapeaux[i].pos.PosX, c.flags[i].PosX);
            BOOST_CHECK_EQUAL(p.Drapeaux[i].pos.PosY, c.flags[i].PosY);
        }

        // Le docking bay (lignes 12..15) ne doit jamais tourner
        // (on verifie directement la grille car CellTest.json contient aussi 1E..1W en ligne 7)
        const auto elemsDock1 = p.getCase({5, 14}).getElements();
        BOOST_REQUIRE_EQUAL(elemsDock1.size(), 2u);
        BOOST_CHECK_EQUAL(elemsDock1[0].type, board::TypeCase::CASE_SIMPLE);
        BOOST_CHECK_EQUAL(elemsDock1[0].orientation, board::Orientation::EST);
        BOOST_CHECK_EQUAL(elemsDock1[1].type, board::TypeCase::START_DOCK_1);
        BOOST_CHECK_EQUAL(elemsDock1[1].orientation, board::Orientation::NORD);

        const auto elemsDock7 = p.getCase({0, 14}).getElements();
        BOOST_REQUIRE_EQUAL(elemsDock7.size(), 2u);
        BOOST_CHECK_EQUAL(elemsDock7[1].type, board::TypeCase::START_DOCK_7);
        BOOST_CHECK_EQUAL(elemsDock7[1].orientation, board::Orientation::NORD);
    }
}

BOOST_AUTO_TEST_CASE(TrouverQuaiDepartEtRechargement) {
    board::Plateau vide;
    BOOST_CHECK(!vide.trouverQuaiDepart(1).has_value());
    BOOST_CHECK(!vide.trouverQuaiDepart(0).has_value());
    BOOST_CHECK(!vide.trouverQuaiDepart(99).has_value());

    // Docking_Bay_1 contient des cases composites (ex: aE_5N_bW) :
    // trouverQuaiDepart doit bien renvoyer l'orientation du quai (NORD)
    board::Plateau p;
    p.loadPlateau("assets/boards/Maelstrom.json", board::Orientation::NORD, "assets/boards/Docking_Bay_1.json");

    const std::array<int, 8> expectedX = {5, 6, 3, 8, 1, 10, 0, 11};
    for (int num = 1; num <= 8; ++num) {
        auto q = p.trouverQuaiDepart(num);
        BOOST_REQUIRE(q.has_value());
        BOOST_CHECK_EQUAL(q->numero, num);
        BOOST_CHECK_EQUAL(q->pos.PosX, expectedX[num - 1]);
        BOOST_CHECK_EQUAL(q->pos.PosY, 14);
        BOOST_CHECK_EQUAL(q->orientation, board::Orientation::NORD);
    }
    BOOST_CHECK(!p.trouverQuaiDepart(0).has_value());
    BOOST_CHECK(!p.trouverQuaiDepart(9).has_value());
    BOOST_CHECK(!p.trouverQuaiDepart(-1).has_value());

    // Verification de quelques drapeaux connus sur Maelstrom [[9,1],[4,12],[12,7]]
    BOOST_REQUIRE_EQUAL(p.Drapeaux.size(), 3u);
    BOOST_CHECK_EQUAL(p.Drapeaux[0].pos.PosX, 8);
    BOOST_CHECK_EQUAL(p.Drapeaux[0].pos.PosY, 0);
    BOOST_CHECK_EQUAL(p.Drapeaux[1].pos.PosX, 3);
    BOOST_CHECK_EQUAL(p.Drapeaux[1].pos.PosY, 11);
    BOOST_CHECK_EQUAL(p.Drapeaux[2].pos.PosX, 11);
    BOOST_CHECK_EQUAL(p.Drapeaux[2].pos.PosY, 6);

    // Verification d'un mur connu sur Docking_Bay_1 (aE_5N_bW en (1,14))
    BOOST_CHECK(p.passageBloque({1, 14}, board::Orientation::OUEST));
    BOOST_CHECK(p.passageBloque({0, 14}, board::Orientation::EST));

    // Rechargement d'un plateau minimal : les anciennes cases et drapeaux sont remplaces
    TempJsonFile miniBoard(
        "test/client/test_boards/tmp_mini_board.json",
        R"({"name":"Mini","width":12,"height":1,"grid":"aE__?X aE aE aE aE aE aE aE aE aE aE aE","flags":[[1,1]]})"
    );
    p.loadPlateau(miniBoard.path, board::Orientation::NORD, kDockingTestBoard);
    BOOST_CHECK_EQUAL(p.getLargeur(), 12);
    BOOST_CHECK_EQUAL(p.getHauteur(), 5);
    BOOST_CHECK_EQUAL(p.nom, "tmp_mini_board");
    BOOST_REQUIRE_EQUAL(p.Drapeaux.size(), 1u);
    BOOST_CHECK_EQUAL(p.Drapeaux[0].id, 1);
    BOOST_CHECK_EQUAL(p.Drapeaux[0].pos.PosX, 0);
    BOOST_CHECK_EQUAL(p.Drapeaux[0].pos.PosY, 0);

    // Cellule "aE__?X" : token vide ignore, symbole inconnu '?X' => CASE_SIMPLE orientation NORD
    const auto elems0 = p.getCase({0, 0}).getElements();
    BOOST_REQUIRE_EQUAL(elems0.size(), 2u);
    BOOST_CHECK_EQUAL(elems0[0].type, board::TypeCase::CASE_SIMPLE);
    BOOST_CHECK_EQUAL(elems0[0].orientation, board::Orientation::EST);
    BOOST_CHECK_EQUAL(elems0[1].type, board::TypeCase::CASE_SIMPLE);
    BOOST_CHECK_EQUAL(elems0[1].orientation, board::Orientation::NORD);

    // Les drapeaux malformes (non-array ou taille < 2) sont ignores sans erreur
    TempJsonFile malformedFlags(
        "test/client/test_boards/tmp_malformed_flags.json",
        R"({"name":"MF","width":12,"height":1,"grid":"aE aE aE aE aE aE aE aE aE aE aE aE","flags":[[2,1],42,[5],[7,1]]})"
    );
    p.loadPlateau(malformedFlags.path, board::Orientation::NORD, kDockingTestBoard);
    BOOST_REQUIRE_EQUAL(p.Drapeaux.size(), 2u);
    BOOST_CHECK_EQUAL(p.Drapeaux[0].id, 1);
    BOOST_CHECK_EQUAL(p.Drapeaux[0].pos.PosX, 1);
    BOOST_CHECK_EQUAL(p.Drapeaux[0].pos.PosY, 0);
    BOOST_CHECK_EQUAL(p.Drapeaux[1].id, 2);
    BOOST_CHECK_EQUAL(p.Drapeaux[1].pos.PosX, 6);
    BOOST_CHECK_EQUAL(p.Drapeaux[1].pos.PosY, 0);
}

BOOST_AUTO_TEST_CASE(ChargementDeTousLesPlateauxAssets) {
    const std::array<std::string, 8> boards = {
        "assets/boards/Caroussel.json",
        "assets/boards/Coffre-fort.json",
        "assets/boards/Coupe-Coupe.json",
        "assets/boards/Croix.json",
        "assets/boards/Echangeur.json",
        "assets/boards/Echec.json",
        "assets/boards/Ilot.json",
        "assets/boards/Maelstrom.json"
    };
    const std::array<std::string, 2> dockingBays = {
        "assets/boards/Docking_Bay_1.json",
        "assets/boards/Docking_Bay_2.json"
    };

    board::Plateau p;
    for (const auto& boardPath : boards) {
        for (const auto& dockPath : dockingBays) {
            BOOST_REQUIRE_NO_THROW(p.loadPlateau(boardPath, board::Orientation::NORD, dockPath));
            BOOST_CHECK_EQUAL(p.getLargeur(), 12);
            BOOST_CHECK_EQUAL(p.getHauteur(), 16);
            BOOST_CHECK(!p.nom.empty());
            BOOST_CHECK(!p.getDockingBay().empty());
            BOOST_CHECK(!p.Drapeaux.empty());

            for (size_t i = 0; i < p.Drapeaux.size(); ++i) {
                BOOST_CHECK_EQUAL(p.Drapeaux[i].id, static_cast<int>(i + 1));
                BOOST_CHECK_GE(p.Drapeaux[i].pos.PosX, 0);
                BOOST_CHECK_LT(p.Drapeaux[i].pos.PosX, 12);
                BOOST_CHECK_GE(p.Drapeaux[i].pos.PosY, 0);
                BOOST_CHECK_LT(p.Drapeaux[i].pos.PosY, 12);
            }

            for (int num = 1; num <= 8; ++num) {
                auto q = p.trouverQuaiDepart(num);
                BOOST_REQUIRE(q.has_value());
                BOOST_CHECK_EQUAL(q->numero, num);
                BOOST_CHECK_GE(q->pos.PosY, 12);
                BOOST_CHECK_LT(q->pos.PosY, 16);
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()
