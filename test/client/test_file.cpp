//
// Created by npolo on 30/11/2026.
//

#include <boost/test/unit_test.hpp>

#include "../../src/client/file/path.h"
#include "../../src/client/file/file.h"

#include <cstdio>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

BOOST_AUTO_TEST_SUITE(FileSuite)

BOOST_AUTO_TEST_CASE(PathManipulationEtStrings) {
    file::path vide;
    BOOST_CHECK_EQUAL(vide.string(), "");

    file::path pNull(static_cast<const char*>(nullptr));
    BOOST_CHECK_EQUAL(pNull.string(), "");

    file::path pStd(std::string("assets/boards/map.json"));
    BOOST_CHECK_EQUAL(std::string(pStd), "assets/boards/map.json");
    BOOST_CHECK_EQUAL(std::string(pStd.c_str()), "assets/boards/map.json");
    BOOST_CHECK_EQUAL(pStd.stem().string(), "map");
    BOOST_CHECK_EQUAL(pStd.extension(), ".json");

    // Cas particuliers stem / extension
    BOOST_CHECK_EQUAL(file::path(".").stem().string(), ".");
    BOOST_CHECK_EQUAL(file::path("..").stem().string(), "..");
    BOOST_CHECK_EQUAL(file::path(".gitignore").stem().string(), ".gitignore");
    BOOST_CHECK_EQUAL(file::path("Makefile").stem().string(), "Makefile");

    BOOST_CHECK_EQUAL(file::path(".").extension(), ".");
    BOOST_CHECK_EQUAL(file::path("..").extension(), "..");
    BOOST_CHECK_EQUAL(file::path(".hidden").extension(), ".hidden");
    BOOST_CHECK_EQUAL(file::path("sans_ext").extension(), "sans_ext");

    // Operateur /
    BOOST_CHECK_EQUAL((file::path("") / file::path("a")).string(), "a");
    BOOST_CHECK_EQUAL((file::path("a") / file::path("")).string(), "a");
    BOOST_CHECK_EQUAL((file::path("dir/") / file::path("f.txt")).string(), "dir/f.txt");
    BOOST_CHECK_EQUAL((file::path("dir\\") / file::path("f.txt")).string(), "dir\\f.txt");
    BOOST_CHECK_EQUAL((file::path("dir") / file::path("f.txt")).string(), "dir/f.txt");
}

BOOST_AUTO_TEST_CASE(FileOperationsSysteme) {
    const std::string dir = "tmp_boost_test_dir";
    const std::string fpath = dir + "/sample.json";

    ::mkdir(dir.c_str(), 0755);
    {
        std::ofstream ofs(fpath);
        ofs << R"({"ok": true})";
    }

    const file::path pDir(dir);
    const file::path pFile(fpath);
    const file::path pAbsent(dir + "/inexistant.json");

    BOOST_CHECK(file::file::exists(pDir));
    BOOST_CHECK(file::file::exists(pFile));
    BOOST_CHECK(!file::file::exists(pAbsent));

    BOOST_CHECK(file::file::is_directory(pDir));
    BOOST_CHECK(!file::file::is_directory(pFile));
    BOOST_CHECK(!file::file::is_directory(pAbsent));

    BOOST_CHECK(pFile.is_regular_file());
    BOOST_CHECK(!pDir.is_regular_file());
    BOOST_CHECK(!pAbsent.is_regular_file());

    BOOST_CHECK(file::file::is_regular_file(pFile));
    BOOST_CHECK(!file::file::is_regular_file(pDir));
    BOOST_CHECK(!file::file::is_regular_file(pAbsent));

    BOOST_CHECK_GT(file::file::last_write_time(pFile), 0);
    BOOST_CHECK_EQUAL(file::file::last_write_time(pAbsent), 0);
    BOOST_CHECK(!file::file::format_last_write_time(pFile).empty());
    BOOST_CHECK_EQUAL(file::file::format_last_write_time(pAbsent), "");

    auto entries = file::file::directory_iterator(pDir);
    BOOST_CHECK_EQUAL(entries.size(), 1u);
    BOOST_CHECK(file::file::directory_iterator(pAbsent).empty());

    std::remove(fpath.c_str());
    ::rmdir(dir.c_str());
}

BOOST_AUTO_TEST_SUITE_END()