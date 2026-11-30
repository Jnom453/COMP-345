#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "Game.h"
#include "Map.h"
#include "MapEditor.h"
#include "MapFile.h"
#include "MapView.h"

/**
 * @file Tests_Final.cpp
 * @brief Console test cases for the features added for the final delivery:
 *        finding the critters' route, map files, the map editor, playing on
 *        any map, and the information shown to the player (towers, waves).
 *
 * Run it from the project folder (it needs the maps/ folder with the sample
 * maps): ./final_tests. Each CHECK prints PASS or FAIL and the program returns
 * 0 only if every check passed. The tests that write files do it in a
 * temporary folder, so no file of the project is changed.
 */

namespace fs = std::filesystem;

namespace
{
int passed = 0;
int failed = 0;

void check(bool condition, const std::string& name)
{
    if (condition)
    {
        ++passed;
        std::cout << "  PASS  " << name << "\n";
    }
    else
    {
        ++failed;
        std::cout << "  FAIL  " << name << "\n";
    }
}

// Paints a straight line of path cells (a row or a column) with an editor.
void paintLine(MapEditor& editor, int row1, int column1, int row2, int column2)
{
    editor.setTool(MapEditor::PATH_TOOL);
    for (int r = std::min(row1, row2); r <= std::max(row1, row2); ++r)
        for (int c = std::min(column1, column2); c <= std::max(column1, column2); ++c)
            editor.paint(r, c);
}

// A small valid map: a straight path along row 1, entry on the left, exit on the right.
MapEditor straightEditor()
{
    MapEditor editor(8, 5);
    paintLine(editor, 1, 0, 1, 7);
    editor.setTool(MapEditor::ENTRY_TOOL);
    editor.paint(1, 0);
    editor.setTool(MapEditor::EXIT_TOOL);
    editor.paint(1, 7);
    return editor;
}

// Buys towers on scenery cells that touch the path, as long as coins last.
void placeTowersBesidePath(Game& game, int wanted)
{
    const Map& map = game.getMap();
    for (int r = 0; r < map.getHeight() && game.getTowerCount() < wanted; ++r)
    {
        for (int c = 0; c < map.getWidth() && game.getTowerCount() < wanted; ++c)
        {
            if (map.getCellType(r, c) != SCENERY)
                continue;
            bool touchesPath = map.getCellType(r - 1, c) != SCENERY || map.getCellType(r + 1, c) != SCENERY ||
                               map.getCellType(r, c - 1) != SCENERY || map.getCellType(r, c + 1) != SCENERY;
            if (touchesPath)
                game.placeTower(r, c, Game::DIRECT_DAMAGE);
        }
    }
}

// Seconds until the first critter reaches the exit when there are no towers.
double secondsToFirstEscape(Game& game)
{
    game.startWave();
    for (int i = 0; i < 60 * 600; ++i)
    {
        game.update(1.0 / 60.0);
        if (game.getLives() < Game::STARTING_LIVES)
            return i / 60.0;
    }
    return -1.0;
}

// ------------------------------------------------------------------- Route
void testRoute()
{
    std::cout << "\nRoute of the critters (Map::findPath)\n";

    Map snake = Game::defaultMap();
    std::vector<std::pair<int, int> > route = snake.findPath();
    check(snake.isValid(), "the built-in map is valid");
    check(route.size() == 36, "the built-in map has a route of 36 cells");
    check(route.front().first == snake.getEntryRow() && route.front().second == snake.getEntryColumn(),
          "the route starts at the entry");
    check(route.back().first == snake.getExitRow() && route.back().second == snake.getExitColumn(),
          "the route ends at the exit");

    bool joined = true;
    for (std::size_t i = 1; i < route.size(); ++i)
    {
        int distance = std::abs(route[i].first - route[i - 1].first) + std::abs(route[i].second - route[i - 1].second);
        if (distance != 1 || snake.getCellType(route[i].first, route[i].second) == SCENERY)
            joined = false;
    }
    check(joined, "each step of the route moves to a neighbouring path cell");

    Map blank(6, 6);
    check(blank.findPath().empty(), "a blank map has no route");

    Map cut(6, 3);
    for (int c = 0; c < 6; ++c)
        cut.setCell(1, c, PATH);
    cut.setEntry(1, 0);
    cut.setExit(1, 5);
    cut.setCell(1, 3, SCENERY); // breaks the path
    check(!cut.isValid() && cut.findPath().empty(), "a map whose path is cut has no route");

    Map loop(12, 10);
    std::string error;
    check(MapFile::load("maps/loop.map", loop, error), "the loop map can be loaded");
    check(loop.findPath().size() == 16, "on a map with a loop the route is the shortest one (16 cells)");
}

// -------------------------------------------------------------- Map files
void testMapFiles(const fs::path& temp)
{
    std::cout << "\nMap files (MapFile)\n";

    std::string error;
    Map original = Game::defaultMap();
    std::string file = (temp / "snake.map").string();

    check(MapFile::save(original, file, error), "a valid map can be saved");

    Map loaded(3, 3);
    check(MapFile::load(file, loaded, error), "a saved map can be loaded");
    check(loaded.getWidth() == 12 && loaded.getHeight() == 10, "the loaded map has the saved size");
    bool same = true;
    for (int r = 0; r < 10; ++r)
        for (int c = 0; c < 12; ++c)
            if (loaded.getCellType(r, c) != original.getCellType(r, c))
                same = false;
    check(same, "every cell of the loaded map is the same as the saved one");
    check(loaded.getEntryRow() == original.getEntryRow() && loaded.getExitColumn() == original.getExitColumn(),
          "the entry and the exit are restored");

    Map invalid(5, 5);
    check(!MapFile::save(invalid, (temp / "bad.map").string(), error) && !error.empty(),
          "an invalid map is not saved, and the reason is given");
    check(!fs::exists(temp / "bad.map"), "no file is created for an invalid map");

    Map untouched(4, 4);
    check(!MapFile::load((temp / "missing.map").string(), untouched, error), "a missing file cannot be loaded");
    check(untouched.getWidth() == 4, "a failed load leaves the map unchanged");

    auto writeFile = [&](const std::string& name, const std::string& text)
    {
        std::ofstream out(temp / name);
        out << text;
        return (temp / name).string();
    };
    check(!MapFile::load(writeFile("a.map", "HELLO 1\n5 5\n"), untouched, error), "a wrong first line is refused");
    check(!MapFile::load(writeFile("b.map", "TDMAP 1\n2 5\n..\n..\n..\n..\n..\n"), untouched, error),
          "a size below the minimum is refused");
    check(!MapFile::load(writeFile("c.map", "TDMAP 1\n31 5\n"), untouched, error), "a size above the maximum is refused");
    check(!MapFile::load(writeFile("d.map", "TDMAP 1\n4 3\n....\nE##\n....\n"), untouched, error),
          "a row with the wrong length is refused");
    check(!MapFile::load(writeFile("e.map", "TDMAP 1\n4 3\n....\nE#?X\n....\n"), untouched, error),
          "an unknown symbol is refused");
    check(!MapFile::load(writeFile("f.map", "TDMAP 1\n4 3\nE...\nE#.X\n....\n"), untouched, error),
          "a map with two entries is refused");
    check(!MapFile::load(writeFile("g.map", "TDMAP 1\n5 3\n.....\nE#.#X\n.....\n"), untouched, error),
          "a map whose entry and exit are not joined is refused");
    check(MapFile::load(writeFile("h.map", "TDMAP 1\n4 3\n....\nE##X\n....\n"), untouched, error),
          "a small valid map written by hand is accepted");

    std::vector<std::string> names = MapFile::list(temp.string());
    check(!names.empty() && names.front() == "a", "list gives names without the extension, in alphabetical order");
    writeFile("notes.txt", "not a map");
    check(MapFile::list(temp.string()).size() == names.size(), "list ignores files that are not .map files");
    check(MapFile::list((temp / "nothing").string()).empty(), "list of a missing folder is empty");

    check(MapFile::cleanName("my map!*#1") == "mymap1", "cleanName keeps letters and digits only");
    check(MapFile::cleanName("a-b_c") == "a-b_c", "cleanName keeps - and _");
    check(MapFile::cleanName(std::string(60, 'x')).size() == 24, "cleanName limits the length to 24");
    check(MapFile::pathFor("spiral") == "maps/spiral.map", "pathFor gives maps/<name>.map");
}

// ------------------------------------------------------------- Map editor
void testEditor(const fs::path& temp)
{
    std::cout << "\nMap editor (MapEditor)\n";

    MapEditor blank(10, 6);
    check(blank.getMap().getWidth() == 10 && blank.getMap().getHeight() == 6, "the editor starts with the chosen size");
    check(!blank.isValid(), "a blank map is not valid");
    check(blank.getProblem().find("entry") != std::string::npos, "the problem of a blank map is the missing entry");

    MapEditor tooBig(100, 1);
    check(tooBig.getMap().getWidth() == Map::MAX_SIZE && tooBig.getMap().getHeight() == Map::MIN_SIZE,
          "the starting size is kept between the limits");

    MapEditor editor = straightEditor();
    check(editor.isValid() && editor.getProblem().empty(), "a path from the entry to the exit makes the map valid");
    check(editor.getMap().findPath().size() == 8, "the route of the straight map has 8 cells");

    editor.setTool(MapEditor::SCENERY_TOOL);
    editor.paint(1, 4);
    check(!editor.isValid() && editor.getProblem().find("not joined") != std::string::npos,
          "painting scenery on the path cuts it, and the problem is explained");
    editor.setTool(MapEditor::PATH_TOOL);
    check(editor.paint(1, 4) && editor.isValid(), "painting the path again repairs the map");
    check(!editor.paint(1, 4), "painting a cell that already has that type changes nothing");

    editor.setTool(MapEditor::ENTRY_TOOL);
    editor.paint(1, 2);
    check(editor.getMap().getEntryColumn() == 2 && editor.getMap().getCellType(1, 0) == PATH,
          "a new entry replaces the old one, which becomes a path cell");
    editor.setTool(MapEditor::ENTRY_TOOL);
    check(!editor.paint(1, 7), "the entry cannot be painted on the exit");
    check(editor.getMap().getExitColumn() == 7, "the exit stays where it was");

    editor.setTool(MapEditor::ENTRY_TOOL);
    editor.paint(3, 3); // a scenery cell becomes the entry (and a path cell)
    check(editor.getMap().getEntryRow() == 3 && editor.getMap().getCellType(3, 3) == ENTRY,
          "the entry can be painted on a scenery cell");
    check(!editor.isValid(), "an entry that is not joined to the path makes the map invalid");

    editor.setTool(MapEditor::SCENERY_TOOL);
    editor.paint(3, 3);
    check(editor.getMap().getEntryRow() == -1, "painting scenery over the entry removes the entry");

    check(!editor.paint(-1, 0) && !editor.paint(0, 99), "painting outside the map does nothing");

    MapEditor sized = straightEditor();
    check(sized.resize(12, 7), "the map can be made bigger");
    check(sized.getMap().getWidth() == 12 && sized.getMap().getHeight() == 7 && sized.isValid(),
          "after making it bigger the cells and the validity are kept");
    check(sized.resize(5, 5), "the map can be made smaller");
    check(sized.getMap().getExitRow() == -1 && !sized.isValid(), "an exit that no longer fits is removed");
    check(!sized.resize(2, 5) && !sized.resize(5, 31), "a size outside the limits is refused");
    check(!sized.resize(5, 5), "the same size changes nothing");

    MapEditor cleared = straightEditor();
    cleared.clear();
    check(cleared.getMap().getWidth() == 8 && cleared.getMap().getEntryRow() == -1 && !cleared.isValid(),
          "clear keeps the size and removes everything else");

    // Saving and loading go to the maps/ folder of the current folder, so the
    // test moves into the temporary folder first.
    fs::path before = fs::current_path();
    fs::current_path(temp);
    MapEditor toSave = straightEditor();
    check(toSave.save("my map!"), "a valid map can be saved from the editor");
    check(fs::exists(temp / "maps" / "mymap.map"), "the file is maps/<cleaned name>.map");
    check(!blank.save("x"), "the editor refuses to save an invalid map");
    check(!toSave.save("!!!"), "the editor refuses an empty name");

    MapEditor loader;
    check(loader.load("maps/mymap.map") && loader.isValid() && loader.getMap().getWidth() == 8,
          "a saved map can be loaded in the editor");
    check(!loader.load("maps/nothing.map") && loader.getMap().getWidth() == 8,
          "a failed load keeps the map being edited");
    fs::current_path(before);
}

// ------------------------------------------------------------ Game on maps
void testGameOnMaps()
{
    std::cout << "\nPlaying on any map (Game)\n";

    Game builtIn;
    check(builtIn.getPath().size() == 36, "the default game uses the built-in map");

    std::vector<std::string> names = MapFile::list(MapFile::DIRECTORY);
    check(names.size() >= 4, "the maps/ folder has the sample maps (run the tests from the project folder)");

    for (std::size_t i = 0; i < names.size(); ++i)
    {
        Map map(3, 3);
        std::string error;
        bool loaded = MapFile::load(MapFile::pathFor(names[i]), map, error);
        check(loaded, "sample map " + names[i] + " can be loaded");
        if (!loaded)
            continue;

        Game game(map);
        check(game.getPath().size() == map.findPath().size() && game.getPath().size() > 1,
              "sample map " + names[i] + ": the game walks the critters along its route");

        placeTowersBesidePath(game, 3);
        bool built = game.getTowerCount() == 3;
        game.startWave();
        int ticks = 0;
        while (game.getState() == Game::WAVE_RUNNING && ticks < 60 * 600)
        {
            game.update(1.0 / 60.0);
            ++ticks;
        }
        check(built && game.getState() != Game::WAVE_RUNNING,
              "sample map " + names[i] + ": a wave can be played to its end");
    }

    Game game;
    Map invalid(6, 6);
    check(!game.loadMap(invalid), "the game refuses an invalid map");
    check(game.getPath().size() == 36, "the game keeps its map after a refused map");

    Map straight = straightEditor().getMap();
    check(game.loadMap(straight) && game.getPath().size() == 8 && game.getCoins() == Game::STARTING_COINS,
          "the game can start over on another map");
    game.placeTower(0, 0, Game::DIRECT_DAMAGE);
    game.reset();
    check(game.getTowerCount() == 0 && game.getPath().size() == 8, "reset keeps the map and removes the towers");
    check(!game.placeTower(1, 3, Game::DIRECT_DAMAGE), "towers still cannot be placed on the path of a new map");

    // The critters' speed is adjusted to the length of the route: crossing the
    // 76-step spiral takes about as much longer as it is longer than the
    // 35-step built-in map.
    Map spiral(3, 3);
    std::string error;
    if (MapFile::load("maps/spiral.map", spiral, error))
    {
        Game normal;
        Game longer(spiral);
        double timeNormal = secondsToFirstEscape(normal);
        double timeLonger = secondsToFirstEscape(longer);
        double expected = static_cast<double>(longer.getPath().size() - 1) / 35.0;
        check(timeNormal > 0 && std::fabs(timeLonger / timeNormal - expected) < 0.1 * expected,
              "the crossing time grows with the length of the route");
    }
}

// ------------------------------------------------------------- Information
void testInformation()
{
    std::cout << "\nInformation for the player (towers and waves)\n";

    Game::TowerInfo direct = Game::towerInfo(Game::DIRECT_DAMAGE);
    check(direct.name == "Direct Damage Tower" && direct.cost == 100 && direct.refund == 50 &&
          direct.power == 20 && std::fabs(direct.range - 3.0) < 1e-9 && std::fabs(direct.rateOfFire - 1.0) < 1e-9,
          "tower info: Direct Damage (100 coins, refund 50, power 20, range 3, rate 1)");
    Game::TowerInfo area = Game::towerInfo(Game::AREA_DAMAGE);
    check(area.cost == 150 && area.power == 12 && std::fabs(area.range - 2.5) < 1e-9,
          "tower info: Area Damage (150 coins, power 12, range 2.5)");
    Game::TowerInfo slow = Game::towerInfo(Game::SLOW);
    check(slow.cost == 125 && slow.power == 8 && !slow.description.empty(),
          "tower info: Slow (125 coins, power 8) with a description");
    check(Game::towerInfo(Game::AREA_DAMAGE).cost == Game::towerCost(Game::AREA_DAMAGE),
          "tower info agrees with towerCost");

    Game game;
    std::vector<Game::WaveSummary> first = game.getWavePreview(1);
    check(first.size() == 1 && first[0].kind == "Normal" && first[0].count == 4 && first[0].hitPoints == 65,
          "wave 1 preview: 4 Normal critters of 65 hit points");

    std::vector<Game::WaveSummary> fifth = game.getWavePreview(5);
    bool hasTank = false;
    int total = 0;
    for (std::size_t i = 0; i < fifth.size(); ++i)
    {
        total += fifth[i].count;
        if (fifth[i].kind == "Tank")
            hasTank = true;
    }
    check(hasTank && total == 8, "wave 5 preview: 8 critters, including Tanks");

    std::vector<Game::WaveSummary> eighth = game.getWavePreview(8);
    int bosses = 0;
    for (std::size_t i = 0; i < eighth.size(); ++i)
        if (eighth[i].kind == "Boss")
            bosses += eighth[i].count;
    check(bosses == 1, "wave 8 preview: exactly one Boss");
    check(game.getWavePreview(0).size() == game.getWavePreview(1).size(), "a wave number below 1 shows wave 1");

    // The preview is the wave that will really come.
    game.startWave();
    check(game.getCritterCount() == first[0].count && game.getCritter(0).getHitPoints() == first[0].hitPoints,
          "the previewed wave is the one that starts");
    check(game.getCritter(0).getKind() == "Normal" && game.getCritter(0).getReward() == first[0].reward,
          "the previewed reward and kind match the real critters");
}

// The layout helper used by the window: cell size, centre of a cell, clicks.
void testMapView()
{
    std::cout << "\n-- Map view (layout of the map in the window)\n";

    MapView big = MapView::fit(12, 10, 20.f, 100.f, 640.f, 500.f, 52.f);
    check(big.cell == 50.f, "a 12 x 10 map in 640 x 500 uses cells of 50 pixels (height is the limit)");

    MapView small = MapView::fit(3, 3, 20.f, 100.f, 640.f, 500.f, 52.f);
    check(small.cell == 52.f, "a tiny map is not drawn with cells bigger than the maximum");

    MapView wide = MapView::fit(30, 30, 20.f, 100.f, 640.f, 500.f, 52.f);
    check(wide.cell == 16.f, "a 30 x 30 map still fits: 500 / 30 gives cells of 16 pixels");
    check(wide.cell * 30 <= 500.f && wide.cell * 30 <= 640.f, "the biggest map fits inside the area");

    check(big.y == 100.f, "the map starts at the top of the area");
    check(big.x == 20.f + (640.f - 600.f) / 2.f, "the map is centred horizontally");

    check(big.centerX(0) == big.x + 25.f && big.centerY(0) == big.y + 25.f, "the centre of cell (0,0) is half a cell from the corner");
    check(big.centerX(2.5) == big.x + 3.f * 50.f, "a fractional column is placed between two cells");

    int row = -1, column = -1;
    check(big.cellAt(big.x + 3.f, big.y + 3.f, row, column) && row == 0 && column == 0, "a click near the top left corner is cell (0,0)");
    check(big.cellAt(big.x + 51.f, big.y + 120.f, row, column) && row == 2 && column == 1, "a click at (51,120) from the corner is row 2, column 1");
    check(!big.cellAt(big.x - 1.f, big.y + 10.f, row, column), "a click left of the map is outside");
    check(!big.cellAt(big.x + 10.f, big.y - 1.f, row, column), "a click above the map is outside");
    check(!big.cellAt(big.x + 12 * 50.f + 1.f, big.y + 10.f, row, column), "a click right of the last column is outside");
    check(!big.cellAt(big.x + 10.f, big.y + 10 * 50.f + 1.f, row, column), "a click under the last row is outside");

    double r = 0, c = 0;
    big.toCellUnits(big.centerX(4), big.centerY(7), r, c);
    check(std::fabs(r - 7.0) < 1e-6 && std::fabs(c - 4.0) < 1e-6, "the pixel centre of cell (7,4) converts back to (7,4)");
}
} // namespace

int main()
{
    std::cout << "Final delivery test cases\n";

    fs::path temp = fs::temp_directory_path() / ("towerdefense_tests_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(temp);

    testRoute();
    testMapFiles(temp);
    testEditor(temp);
    testGameOnMaps();
    testInformation();
    testMapView();

    std::error_code ignored;
    fs::remove_all(temp, ignored);

    std::cout << "\n" << passed << " passed, " << failed << " failed\n";
    return failed == 0 ? 0 : 1;
}
