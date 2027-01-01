#include <boost/test/unit_test.hpp>

#include "../../../src/shared/file/path.h"
#include "../../../src/shared/file/file.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace {

struct TempDirGuard {
    std::string dir;
    std::string sub;
    std::string fileA;
    std::string fileB;

    explicit TempDirGuard(std::string d)
        : dir(std::move(d)),
          sub(dir + "/subdir"),
          fileA(dir + "/alpha.json"),
          fileB(dir + "/beta.txt") {
        ::mkdir(dir.c_str(), 0755);
        ::mkdir(sub.c_str(), 0755);
        std::ofstream(fileA) << R"({"ok": true})";
        std::ofstream(fileB) << "hello";
    }

    ~TempDirGuard() {
        std::remove(fileA.c_str());
        std::remove(fileB.c_str());
        ::rmdir(sub.c_str());
        ::rmdir(dir.c_str());
    }
};

} // namespace

BOOST_AUTO_TEST_SUITE(PathUnitSuite)

BOOST_AUTO_TEST_CASE(ConstructeursEtConversions) {
    file::path vide;
    BOOST_CHECK_EQUAL(vide.string(), "");
    BOOST_CHECK_EQUAL(std::string(vide.c_str()), "");
    BOOST_CHECK_EQUAL(std::string(vide), "");

    file::path pNull(static_cast<const char*>(nullptr));
    BOOST_CHECK_EQUAL(pNull.string(), "");

    file::path pCstr("assets/boards/Maelstrom.json");
    BOOST_CHECK_EQUAL(pCstr.string(), "assets/boards/Maelstrom.json");
    BOOST_CHECK_EQUAL(std::string(pCstr.c_str()), "assets/boards/Maelstrom.json");
    BOOST_CHECK_EQUAL(static_cast<std::string>(pCstr), "assets/boards/Maelstrom.json");

    file::path pStr(std::string("saves/partie.json"));
    BOOST_CHECK_EQUAL(pStr.string(), "saves/partie.json");
}

BOOST_AUTO_TEST_CASE(OperateurSlash) {
    BOOST_CHECK_EQUAL((file::path("") / file::path("")).string(), "");
    BOOST_CHECK_EQUAL((file::path("") / file::path("a.json")).string(), "a.json");
    BOOST_CHECK_EQUAL((file::path("dir") / file::path("")).string(), "dir");
    BOOST_CHECK_EQUAL((file::path("dir/") / file::path("f.txt")).string(), "dir/f.txt");
    BOOST_CHECK_EQUAL((file::path("dir\\") / file::path("f.txt")).string(), "dir\\f.txt");
    BOOST_CHECK_EQUAL((file::path("dir") / file::path("f.txt")).string(), "dir/f.txt");
    BOOST_CHECK_EQUAL((file::path("a") / file::path("b") / file::path("c.json")).string(), "a/b/c.json");
}

BOOST_AUTO_TEST_CASE(StemEtExtensionCasExhaustifs) {
    // Cas standards
    BOOST_CHECK_EQUAL(file::path("assets/boards/map.json").stem().string(), "map");
    BOOST_CHECK_EQUAL(file::path("assets/boards/map.json").extension(), ".json");
    BOOST_CHECK_EQUAL(file::path("C:\\jeux\\saves\\run.json").stem().string(), "run");
    BOOST_CHECK_EQUAL(file::path("C:\\jeux\\saves\\run.json").extension(), ".json");

    // Extensions multiples : seul le dernier point separe l'extension
    BOOST_CHECK_EQUAL(file::path("archive.tar.gz").stem().string(), "archive.tar");
    BOOST_CHECK_EQUAL(file::path("archive.tar.gz").extension(), ".gz");

    // Fichier sans extension et dossier avec point dans le nom parent
    BOOST_CHECK_EQUAL(file::path("Makefile").stem().string(), "Makefile");
    BOOST_CHECK_EQUAL(file::path("Makefile").extension(), "Makefile");
    BOOST_CHECK_EQUAL(file::path("dir.v1/README").stem().string(), "README");
    BOOST_CHECK_EQUAL(file::path("dir.v1/README").extension(), "README");

    // Fichiers caches et chemins speciaux
    BOOST_CHECK_EQUAL(file::path(".gitignore").stem().string(), ".gitignore");
    BOOST_CHECK_EQUAL(file::path(".gitignore").extension(), ".gitignore");
    BOOST_CHECK_EQUAL(file::path("/home/user/.env").stem().string(), ".env");
    BOOST_CHECK_EQUAL(file::path("/home/user/.env").extension(), ".env");
    BOOST_CHECK_EQUAL(file::path(".").stem().string(), ".");
    BOOST_CHECK_EQUAL(file::path(".").extension(), ".");
    BOOST_CHECK_EQUAL(file::path("..").stem().string(), "..");
    BOOST_CHECK_EQUAL(file::path("..").extension(), "..");
    BOOST_CHECK_EQUAL(file::path("").stem().string(), "");
    BOOST_CHECK_EQUAL(file::path("").extension(), "");
    BOOST_CHECK_EQUAL(file::path("dir/").stem().string(), "");
    BOOST_CHECK_EQUAL(file::path("dir/").extension(), "");
}

BOOST_AUTO_TEST_CASE(OperationsSystemeEtDirectoryIterator) {
    TempDirGuard tmp("test/client/Temporary/unit_path_test_dir");
    const file::path pDir(tmp.dir);
    const file::path pSub(tmp.sub);
    const file::path pFileA(tmp.fileA);
    const file::path pAbsent(tmp.dir + "/inexistant.json");

    // exists
    BOOST_CHECK(file::file::exists(pDir));
    BOOST_CHECK(file::file::exists(pSub));
    BOOST_CHECK(file::file::exists(pFileA));
    BOOST_CHECK(!file::file::exists(pAbsent));

    // is_directory
    BOOST_CHECK(file::file::is_directory(pDir));
    BOOST_CHECK(file::file::is_directory(pSub));
    BOOST_CHECK(!file::file::is_directory(pFileA));
    BOOST_CHECK(!file::file::is_directory(pAbsent));

    // is_regular_file (methode membre et methode statique)
    BOOST_CHECK(pFileA.is_regular_file());
    BOOST_CHECK(!pDir.is_regular_file());
    BOOST_CHECK(!pAbsent.is_regular_file());
    BOOST_CHECK(file::file::is_regular_file(pFileA));
    BOOST_CHECK(!file::file::is_regular_file(pDir));
    BOOST_CHECK(!file::file::is_regular_file(pAbsent));

    // last_write_time et format_last_write_time ("DD/MM/YYYY HH:MM:SS")
    BOOST_CHECK_GT(file::file::last_write_time(pFileA), 0);
    BOOST_CHECK_EQUAL(file::file::last_write_time(pAbsent), 0);
    BOOST_CHECK_EQUAL(file::file::format_last_write_time(pAbsent), "");

    const std::string formatted = file::file::format_last_write_time(pFileA);
    BOOST_REQUIRE_EQUAL(formatted.size(), 19u);
    BOOST_CHECK_EQUAL(formatted[2], '/');
    BOOST_CHECK_EQUAL(formatted[5], '/');
    BOOST_CHECK_EQUAL(formatted[10], ' ');
    BOOST_CHECK_EQUAL(formatted[13], ':');
    BOOST_CHECK_EQUAL(formatted[16], ':');
    for (size_t i : {0u, 1u, 3u, 4u, 6u, 7u, 8u, 9u, 11u, 12u, 14u, 15u, 17u, 18u}) {
        BOOST_CHECK(std::isdigit(static_cast<unsigned char>(formatted[i])));
    }

    // directory_iterator : inclut alpha.json, beta.txt, subdir (exclut . et ..)
    auto entries = file::file::directory_iterator(pDir);
    BOOST_CHECK_EQUAL(entries.size(), 3u);
    std::vector<std::string> noms;
    for (const auto& e : entries) noms.push_back(e.string());
    BOOST_CHECK(std::find(noms.begin(), noms.end(), tmp.fileA) != noms.end());
    BOOST_CHECK(std::find(noms.begin(), noms.end(), tmp.fileB) != noms.end());
    BOOST_CHECK(std::find(noms.begin(), noms.end(), tmp.sub) != noms.end());

    // Repertoire vide, fichier regulier et inexistant -> vecteur vide
    BOOST_CHECK(file::file::directory_iterator(pSub).empty());
    BOOST_CHECK(file::file::directory_iterator(pFileA).empty());
    BOOST_CHECK(file::file::directory_iterator(pAbsent).empty());
}

BOOST_AUTO_TEST_SUITE_END()
