#include <algorithm>
#include <cmath>
#include <iomanip>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include <SFML/Graphics.hpp>

#include "FontLoader.h"
#include "Game.h"
#include "MapEditor.h"
#include "MapFile.h"
#include "MapView.h"

/**
 * @file game_main.cpp
 * @brief The SFML window of the game: map menu, map editor and the game itself.
 *
 * The window has three screens:
 *
 * 1. MENU: the player chooses a map (the built-in one or a file of the maps/
 *    folder), or starts the editor.
 *      UP / DOWN choose a map, ENTER play it, E edit it, N make a new map,
 *      ESC quit.
 *
 * 2. EDITOR: the player draws a map (see MapEditor).
 *      1 scenery, 2 path, 3 entry, 4 exit (then click or drag on the map),
 *      LEFT / RIGHT change the width, UP / DOWN change the height,
 *      C clear, S save (type a name, then ENTER), P try the map in the game,
 *      ESC back.
 *
 * 3. PLAY: the game (see Game).
 *      1, 2, 3 choose the tower to build, left click on a green cell to buy
 *      and place it, left click on a tower to select it, left click on a
 *      critter to inspect it,
 *      U level up, P / B / F add Splash / Burning / Freezing,
 *      T change the targeting strategy, S sell the tower,
 *      SPACE start the next wave, R restart, ESC back.
 *
 * This file only draws and turns clicks and key presses into calls on Game,
 * MapEditor and MapFile. No rule of the game is decided here.
 */

namespace
{
// Size of the window and of the areas inside it, in pixels.
const unsigned WINDOW_W = 1080;
const unsigned WINDOW_H = 780;

// The map is drawn in this rectangle, whatever its size (see MapView::fit).
const float MAP_AREA_X = 20.f;
const float MAP_AREA_Y = 100.f;
const float MAP_AREA_W = 640.f;
const float MAP_AREA_H = 500.f;
const float MAX_CELL = 52.f;

// The information panels are on the right of the map.
const float PANEL_X = 690.f;

const sf::Color BACKGROUND(35, 40, 50);

// ---------------------------------------------------------------- colours
sf::Color cellColor(int type)
{
    if (type == ENTRY) return sf::Color(70, 160, 240);
    if (type == EXIT)  return sf::Color(230, 75, 75);
    if (type == PATH)  return sf::Color(190, 145, 90);
    return sf::Color(75, 165, 105);
}

// Colour used for each tower type (orange = direct, purple = area, cyan = slow).
sf::Color towerColor(int type)
{
    if (type == Game::AREA_DAMAGE) return sf::Color(160, 90, 220);
    if (type == Game::SLOW)        return sf::Color(60, 190, 220);
    return sf::Color(240, 150, 40);
}

// Colour and size of a critter, by kind (the kinds come from the critter
// factories): normal = red, fast = yellow, tank = blue-grey, boss = purple.
sf::Color critterColor(const std::string& kind)
{
    if (kind == "Fast") return sf::Color(240, 220, 60);
    if (kind == "Tank") return sf::Color(110, 130, 190);
    if (kind == "Boss") return sf::Color(170, 40, 200);
    return sf::Color(225, 50, 50);
}

float critterRadius(const std::string& kind)
{
    if (kind == "Fast") return 8.f;
    if (kind == "Tank") return 13.f;
    if (kind == "Boss") return 17.f;
    return 11.f;
}

std::string oneDecimal(double value)
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(1) << value;
    return out.str();
}

// One map the player can choose in the menu.
struct MapEntry
{
    std::string name;
    Map map;
    bool builtIn;
};

// The three screens of the window.
enum class Screen { MENU, EDITOR, PLAY };

// ---------------------------------------------------------------------------
// App holds everything the window needs: the current screen and the state of
// each screen. main() only feeds it events and asks it to update and draw.
// ---------------------------------------------------------------------------
class App
{
public:
    App(sf::RenderWindow& window, const sf::Font& font, bool hasFont)
        : window(window), font(font), hasFont(hasFont),
          menuIndex(0), editorNaming(false), editorPainting(false), ignoreText(false),
          playFromEditor(false), selectedType(Game::DIRECT_DAMAGE),
          selectedRow(-1), selectedColumn(-1), selectedCritter(-1)
    {
        reloadMaps("");
    }

    // Called for every event of the window.
    void handle(const sf::Event& event)
    {
        if (event.is<sf::Event::Closed>())
        {
            window.close();
            return;
        }
        switch (screen)
        {
        case Screen::MENU:   handleMenu(event);   break;
        case Screen::EDITOR: handleEditor(event); break;
        case Screen::PLAY:   handlePlay(event);   break;
        }
    }

    // Called once per frame, after the events.
    void update()
    {
        double seconds = clock.restart().asSeconds();
        if (seconds > 0.1)
            seconds = 0.1; // after a pause (window dragged...) do not jump ahead
        if (screen == Screen::PLAY)
            game.update(seconds);
        ignoreText = false;
    }

    void draw()
    {
        window.clear(BACKGROUND);
        switch (screen)
        {
        case Screen::MENU:   drawMenu();   break;
        case Screen::EDITOR: drawEditor(); break;
        case Screen::PLAY:   drawPlay();   break;
        }
        window.display();
    }

private:
    sf::RenderWindow& window;
    const sf::Font& font;
    bool hasFont;
    sf::Clock clock; // measures the time between two frames

    Screen screen = Screen::MENU;

    // ---- menu
    std::vector<MapEntry> entries;
    int menuIndex;
    std::string menuNote;

    // ---- editor
    MapEditor editor;
    std::string editorNote;
    std::string editorName;
    bool editorNaming;   // true while the player types the name to save
    std::string nameText;
    bool editorPainting; // true while the mouse button is held down on the map
    bool ignoreText;     // the letter of the key that opened the name box is not part of the name

    // ---- play
    Game game;
    std::string playName;
    bool playFromEditor; // ESC goes back to the editor instead of the menu
    int selectedType;    // tower type to build with the next click
    int selectedRow;     // cell of the selected tower (-1 means none)
    int selectedColumn;
    int selectedCritter; // index of the inspected critter (-1 means none)

    // ------------------------------------------------------------ drawing tools
    void text(const std::string& str, float x, float y, unsigned size,
              sf::Color color = sf::Color::White)
    {
        if (!hasFont)
            return;
        sf::Text label(font, str, size);
        label.setFillColor(color);
        label.setPosition({x, y});
        window.draw(label);
    }

    void line(float x1, float y1, float x2, float y2, sf::Color color)
    {
        sf::Vertex points[2];
        points[0].position = {x1, y1};
        points[0].color = color;
        points[1].position = {x2, y2};
        points[1].color = color;
        window.draw(points, 2, sf::PrimitiveType::Lines);
    }

    void rect(float x, float y, float w, float h, sf::Color fill)
    {
        sf::RectangleShape shape({w, h});
        shape.setPosition({x, y});
        shape.setFillColor(fill);
        window.draw(shape);
    }

    // One coloured square per cell of the map.
    void drawCells(const Map& map, const MapView& view)
    {
        float gap = view.cell >= 24.f ? 2.f : 1.f;
        for (int r = 0; r < map.getHeight(); ++r)
            for (int c = 0; c < map.getWidth(); ++c)
                rect(view.x + c * view.cell, view.y + r * view.cell,
                     view.cell - gap, view.cell - gap, cellColor(map.getCellType(r, c)));
    }

    // Covers everything around the map area, so a range circle or a big
    // critter never draws over the text.
    void coverAroundMapArea()
    {
        rect(0.f, 0.f, static_cast<float>(WINDOW_W), MAP_AREA_Y, BACKGROUND);
        rect(0.f, MAP_AREA_Y + MAP_AREA_H, static_cast<float>(WINDOW_W),
             static_cast<float>(WINDOW_H) - MAP_AREA_Y - MAP_AREA_H, BACKGROUND);
        rect(MAP_AREA_X + MAP_AREA_W, MAP_AREA_Y, static_cast<float>(WINDOW_W) - MAP_AREA_X - MAP_AREA_W,
             MAP_AREA_H, BACKGROUND);
        rect(0.f, MAP_AREA_Y, MAP_AREA_X, MAP_AREA_H, BACKGROUND);
    }

    MapView viewOf(const Map& map) const
    {
        return MapView::fit(map.getWidth(), map.getHeight(), MAP_AREA_X, MAP_AREA_Y,
                            MAP_AREA_W, MAP_AREA_H, MAX_CELL);
    }

    // =========================================================================
    //                                  MENU
    // =========================================================================

    // Fills the list of maps: the built-in map, then the files of maps/.
    // The map named selectName (if any) is selected.
    void reloadMaps(const std::string& selectName)
    {
        entries.clear();
        MapEntry builtIn = { "Classic", Game::defaultMap(), true };
        entries.push_back(builtIn);

        int skipped = 0;
        std::vector<std::string> names = MapFile::list(MapFile::DIRECTORY);
        for (std::size_t i = 0; i < names.size(); ++i)
        {
            Map map(Map::MIN_SIZE, Map::MIN_SIZE);
            std::string error;
            if (MapFile::load(MapFile::pathFor(names[i]), map, error))
            {
                MapEntry entry = { names[i], map, false };
                entries.push_back(entry);
            }
            else
            {
                ++skipped;
            }
        }
        menuNote = skipped > 0 ? std::to_string(skipped) + " file(s) of the maps folder are not valid maps and were skipped."
                               : "";

        menuIndex = 0;
        for (std::size_t i = 0; i < entries.size(); ++i)
            if (entries[i].name == selectName)
                menuIndex = static_cast<int>(i);
    }

    void handleMenu(const sf::Event& event)
    {
        const sf::Event::KeyPressed* key = event.getIf<sf::Event::KeyPressed>();
        if (!key)
            return;
        int count = static_cast<int>(entries.size());
        switch (key->code)
        {
        case sf::Keyboard::Key::Up:    menuIndex = (menuIndex + count - 1) % count; break;
        case sf::Keyboard::Key::Down:  menuIndex = (menuIndex + 1) % count; break;
        case sf::Keyboard::Key::Enter: startPlay(entries[menuIndex].map, entries[menuIndex].name, false); break;
        case sf::Keyboard::Key::E:     startEditor(MapEditor(entries[menuIndex].map), entries[menuIndex].name); break;
        case sf::Keyboard::Key::N:     startEditor(MapEditor(12, 10), "mymap"); break;
        case sf::Keyboard::Key::Escape: window.close(); break;
        default: break;
        }
    }

    void drawMenu()
    {
        text("Tower Defense", 40.f, 24.f, 36);
        text("Choose a map", 40.f, 76.f, 20, sf::Color(200, 220, 255));

        for (int i = 0; i < static_cast<int>(entries.size()); ++i)
        {
            float y = 120.f + i * 34.f;
            bool chosen = (i == menuIndex);
            if (chosen)
                rect(30.f, y - 4.f, 330.f, 32.f, sf::Color(60, 70, 90));
            const MapEntry& entry = entries[i];
            std::string label = entry.name + (entry.builtIn ? " (built-in)" : "");
            text(label, 44.f, y, 18, chosen ? sf::Color(250, 210, 80) : sf::Color::White);
            text(std::to_string(entry.map.getWidth()) + " x " + std::to_string(entry.map.getHeight()),
                 290.f, y + 3.f, 14, sf::Color(170, 170, 170));
        }

        if (!entries.empty())
        {
            const MapEntry& chosen = entries[menuIndex];
            MapView view = MapView::fit(chosen.map.getWidth(), chosen.map.getHeight(),
                                        400.f, 120.f, 640.f, 500.f, 40.f);
            drawCells(chosen.map, view);
            text("Preview: " + chosen.name + ", route of " +
                 std::to_string(chosen.map.findPath().size()) + " cells",
                 400.f, 86.f, 16, sf::Color(170, 170, 170));
        }

        text("[UP/DOWN] choose   [ENTER] play   [E] edit this map   [N] new map   [ESC] quit",
             40.f, 700.f, 16, sf::Color(200, 220, 255));
        text("Saved maps are in the maps folder, next to the game.", 40.f, 730.f, 14, sf::Color(150, 150, 150));
        if (!menuNote.empty())
            text(menuNote, 40.f, 755.f, 14, sf::Color(240, 110, 110));
    }

    // =========================================================================
    //                                 EDITOR
    // =========================================================================

    void startEditor(const MapEditor& newEditor, const std::string& name)
    {
        editor = newEditor;
        editorName = MapFile::cleanName(name);
        editorNote.clear();
        editorNaming = false;
        editorPainting = false;
        screen = Screen::EDITOR;
    }

    void paintAt(int pixelX, int pixelY)
    {
        MapView view = viewOf(editor.getMap());
        int row = 0, column = 0;
        if (view.cellAt(static_cast<float>(pixelX), static_cast<float>(pixelY), row, column))
        {
            editorNote.clear();
            editor.paint(row, column);
        }
    }

    void handleEditor(const sf::Event& event)
    {
        // While the player types a name, the keys are letters, not commands.
        if (editorNaming)
        {
            if (const sf::Event::TextEntered* typed = event.getIf<sf::Event::TextEntered>())
            {
                if (!ignoreText && typed->unicode >= 32 && typed->unicode < 127 && nameText.size() < 24)
                    nameText += static_cast<char>(typed->unicode);
            }
            else if (const sf::Event::KeyPressed* key = event.getIf<sf::Event::KeyPressed>())
            {
                if (key->code == sf::Keyboard::Key::Backspace && !nameText.empty())
                {
                    nameText.pop_back();
                }
                else if (key->code == sf::Keyboard::Key::Escape)
                {
                    editorNaming = false;
                }
                else if (key->code == sf::Keyboard::Key::Enter)
                {
                    if (editor.save(nameText))
                    {
                        editorName = MapFile::cleanName(nameText);
                        editorNaming = false;
                    }
                }
            }
            return;
        }

        if (const sf::Event::MouseButtonPressed* press = event.getIf<sf::Event::MouseButtonPressed>())
        {
            if (press->button == sf::Mouse::Button::Left)
            {
                editorPainting = true;
                paintAt(press->position.x, press->position.y);
            }
        }
        else if (const sf::Event::MouseMoved* moved = event.getIf<sf::Event::MouseMoved>())
        {
            if (editorPainting)
                paintAt(moved->position.x, moved->position.y);
        }
        else if (event.is<sf::Event::MouseButtonReleased>())
        {
            editorPainting = false;
        }
        else if (const sf::Event::KeyPressed* key = event.getIf<sf::Event::KeyPressed>())
        {
            const Map& map = editor.getMap();
            editorNote.clear();
            switch (key->code)
            {
            case sf::Keyboard::Key::Num1: editor.setTool(MapEditor::SCENERY_TOOL); break;
            case sf::Keyboard::Key::Num2: editor.setTool(MapEditor::PATH_TOOL); break;
            case sf::Keyboard::Key::Num3: editor.setTool(MapEditor::ENTRY_TOOL); break;
            case sf::Keyboard::Key::Num4: editor.setTool(MapEditor::EXIT_TOOL); break;
            case sf::Keyboard::Key::Left:  editor.resize(map.getWidth() - 1, map.getHeight()); break;
            case sf::Keyboard::Key::Right: editor.resize(map.getWidth() + 1, map.getHeight()); break;
            case sf::Keyboard::Key::Up:    editor.resize(map.getWidth(), map.getHeight() - 1); break;
            case sf::Keyboard::Key::Down:  editor.resize(map.getWidth(), map.getHeight() + 1); break;
            case sf::Keyboard::Key::C: editor.clear(); break;
            case sf::Keyboard::Key::S:
                if (editor.isValid())
                {
                    editorNaming = true;
                    nameText = editorName;
                    ignoreText = true; // the "s" typed to open the box is not part of the name
                }
                else
                {
                    editorNote = "Cannot save: " + editor.getProblem();
                }
                break;
            case sf::Keyboard::Key::P:
                if (editor.isValid())
                    startPlay(editor.getMap(), "your map", true);
                else
                    editorNote = "Cannot play: " + editor.getProblem();
                break;
            case sf::Keyboard::Key::Escape:
                reloadMaps(editorName);
                screen = Screen::MENU;
                break;
            default: break;
            }
        }
    }

    void drawEditor()
    {
        const Map& map = editor.getMap();
        MapView view = viewOf(map);
        drawCells(map, view);

        text("Map editor", 20.f, 16.f, 30);
        text("Size " + std::to_string(map.getWidth()) + " x " + std::to_string(map.getHeight()),
             20.f, 60.f, 18, sf::Color(200, 220, 255));

        // Tools.
        text("Tools (then click or drag on the map)", PANEL_X, 100.f, 18, sf::Color(250, 210, 80));
        const char* names[] = { "[1] Scenery (green)", "[2] Path (brown)", "[3] Entry (blue)", "[4] Exit (red)" };
        const int types[] = { SCENERY, PATH, ENTRY, EXIT };
        for (int i = 0; i < 4; ++i)
        {
            float y = 130.f + i * 34.f;
            bool chosen = (static_cast<int>(editor.getTool()) == i);
            if (chosen)
                rect(PANEL_X - 8.f, y - 4.f, 330.f, 30.f, sf::Color(60, 70, 90));
            rect(PANEL_X, y, 20.f, 20.f, cellColor(types[i]));
            text(names[i], PANEL_X + 32.f, y, 17, chosen ? sf::Color(250, 210, 80) : sf::Color::White);
        }

        text("[LEFT / RIGHT] width    [UP / DOWN] height", PANEL_X, 280.f, 15);
        text("[C] clear    [S] save    [P] try it in the game", PANEL_X, 304.f, 15);
        text("[ESC] back to the menu", PANEL_X, 328.f, 15);

        // Is the map valid?
        if (editor.isValid())
            text("Valid map: it can be saved and played.", PANEL_X, 380.f, 16, sf::Color(110, 220, 130));
        else
            text(editor.getProblem(), PANEL_X, 380.f, 16, sf::Color(240, 110, 110));

        std::string note = editorNote.empty() ? editor.getMessage() : editorNote;
        text(note, PANEL_X, 420.f, 15, sf::Color(200, 220, 255));

        if (editorNaming)
        {
            rect(PANEL_X - 8.f, 470.f, 370.f, 100.f, sf::Color(20, 24, 32));
            text("Name of the map (letters, digits, - and _):", PANEL_X, 480.f, 15);
            text(nameText + "_", PANEL_X, 510.f, 22, sf::Color(250, 210, 80));
            text("[ENTER] save    [ESC] cancel", PANEL_X, 545.f, 14, sf::Color(170, 170, 170));
        }

        text("The path is where critters walk, the scenery is where towers go.", 20.f, 640.f, 15, sf::Color(170, 170, 170));
        text("A map is valid when one entry and one exit are joined by path cells.", 20.f, 664.f, 15, sf::Color(170, 170, 170));
    }

    // =========================================================================
    //                                  PLAY
    // =========================================================================

    void startPlay(const Map& map, const std::string& name, bool fromEditor)
    {
        if (!game.loadMap(map))
            return;
        playName = name;
        playFromEditor = fromEditor;
        selectedType = Game::DIRECT_DAMAGE;
        selectedRow = selectedColumn = selectedCritter = -1;
        clock.restart();
        screen = Screen::PLAY;
    }

    // Finds the critter on the map closest to a point (in cell units), or -1.
    int critterNear(double row, double column) const
    {
        int best = -1;
        double bestDistance = 0.8; // a click must be within 0.8 cell of a critter
        for (int i = 0; i < game.getCritterCount(); ++i)
        {
            if (!game.isCritterOnMap(i))
                continue;
            double r, c;
            game.getCritterLocation(i, r, c);
            double distance = std::sqrt((r - row) * (r - row) + (c - column) * (c - column));
            if (distance < bestDistance)
            {
                bestDistance = distance;
                best = i;
            }
        }
        return best;
    }

    void handlePlay(const sf::Event& event)
    {
        if (const sf::Event::KeyPressed* key = event.getIf<sf::Event::KeyPressed>())
        {
            switch (key->code)
            {
            case sf::Keyboard::Key::Num1: selectedType = Game::DIRECT_DAMAGE; break;
            case sf::Keyboard::Key::Num2: selectedType = Game::AREA_DAMAGE; break;
            case sf::Keyboard::Key::Num3: selectedType = Game::SLOW; break;
            case sf::Keyboard::Key::Space:
                if (game.startWave())
                    selectedCritter = -1; // the critters of the old wave are gone
                break;
            case sf::Keyboard::Key::U: game.upgradeTower(selectedRow, selectedColumn); break;
            case sf::Keyboard::Key::P: game.addEffect(selectedRow, selectedColumn, Game::SPLASH); break;
            case sf::Keyboard::Key::B: game.addEffect(selectedRow, selectedColumn, Game::BURNING); break;
            case sf::Keyboard::Key::F: game.addEffect(selectedRow, selectedColumn, Game::FREEZING); break;
            case sf::Keyboard::Key::T: game.cycleStrategy(selectedRow, selectedColumn); break;
            case sf::Keyboard::Key::S:
                if (game.sellTower(selectedRow, selectedColumn))
                    selectedRow = selectedColumn = -1;
                break;
            case sf::Keyboard::Key::R:
                game.reset();
                selectedRow = selectedColumn = selectedCritter = -1;
                break;
            case sf::Keyboard::Key::Escape:
                if (playFromEditor)
                {
                    screen = Screen::EDITOR;
                }
                else
                {
                    reloadMaps(playName);
                    screen = Screen::MENU;
                }
                break;
            default: break;
            }
        }
        else if (const sf::Event::MouseButtonPressed* click = event.getIf<sf::Event::MouseButtonPressed>())
        {
            if (click->button == sf::Mouse::Button::Left)
                clickOnMap(static_cast<float>(click->position.x), static_cast<float>(click->position.y));
        }
    }

    // A left click on the map: inspect a critter on the path, or select or
    // build a tower on the scenery.
    void clickOnMap(float px, float py)
    {
        MapView view = viewOf(game.getMap());
        int row = 0, column = 0;
        if (!view.cellAt(px, py, row, column))
            return;

        if (game.getMap().getCellType(row, column) != SCENERY)
        {
            double r, c;
            view.toCellUnits(px, py, r, c);
            selectedCritter = critterNear(r, c);
            return;
        }

        if (game.findTower(row, column) >= 0)
        {
            selectedRow = row;
            selectedColumn = column;
        }
        else if (game.placeTower(row, column, selectedType))
        {
            selectedRow = row;
            selectedColumn = column;
        }
    }

    void drawPlay()
    {
        const Map& map = game.getMap();
        MapView view = viewOf(map);
        float scale = view.cell / 48.f;

        drawCells(map, view);

        // Range of the selected tower.
        int selectedIndex = game.findTower(selectedRow, selectedColumn);
        if (selectedIndex >= 0)
        {
            const Game::PlacedTower& t = game.getPlacedTower(selectedIndex);
            float radius = static_cast<float>(t.tower->getRange()) * view.cell;
            sf::CircleShape range(radius);
            range.setOrigin({radius, radius});
            range.setPosition({view.centerX(t.column), view.centerY(t.row)});
            range.setFillColor(sf::Color(255, 255, 255, 40));
            range.setOutlineColor(sf::Color(255, 255, 255, 160));
            range.setOutlineThickness(2.f);
            window.draw(range);
        }

        // Towers.
        for (int i = 0; i < game.getTowerCount(); ++i)
        {
            const Game::PlacedTower& t = game.getPlacedTower(i);
            float side = view.cell * 0.7f;
            sf::RectangleShape body({side, side});
            body.setOrigin({side / 2.f, side / 2.f});
            body.setPosition({view.centerX(t.column), view.centerY(t.row)});
            body.setFillColor(towerColor(t.type));
            if (i == selectedIndex)
            {
                body.setOutlineColor(sf::Color::White);
                body.setOutlineThickness(3.f);
            }
            window.draw(body);
            unsigned levelSize = static_cast<unsigned>(std::max(12.f, view.cell * 0.5f));
            text(std::to_string(t.tower->getLevel()),
                 view.centerX(t.column) - levelSize * 0.25f,
                 view.centerY(t.row) - levelSize * 0.65f, levelSize, sf::Color::Black);
        }

        // Shots (yellow lines; orange lines and dots are splash hits).
        for (std::size_t i = 0; i < game.getShots().size(); ++i)
        {
            const Game::Shot& s = game.getShots()[i];
            line(view.centerX(s.fromColumn), view.centerY(s.fromRow),
                 view.centerX(s.toColumn), view.centerY(s.toRow),
                 s.splash ? sf::Color(255, 120, 0) : sf::Color(255, 255, 120));
            if (s.splash)
            {
                float mark = std::max(3.f, 6.f * scale);
                sf::CircleShape dot(mark);
                dot.setOrigin({mark, mark});
                dot.setPosition({view.centerX(s.toColumn), view.centerY(s.toRow)});
                dot.setFillColor(sf::Color(255, 120, 0, 190));
                window.draw(dot);
            }
        }

        // Critters: a dot (colour and size depend on the kind) with a green bar
        // showing the hit points left. An orange ring means burning, a light-blue
        // ring means frozen, and a white ring marks the critter being inspected.
        for (int i = 0; i < game.getCritterCount(); ++i)
        {
            if (!game.isCritterOnMap(i))
                continue;
            double r, c;
            game.getCritterLocation(i, r, c);
            float cx = view.centerX(c);
            float cy = view.centerY(r);
            const Critter& critter = game.getCritter(i);

            float radius = std::max(4.f, critterRadius(critter.getKind()) * scale);
            sf::CircleShape dot(radius);
            dot.setOrigin({radius, radius});
            dot.setPosition({cx, cy});
            dot.setFillColor(critterColor(critter.getKind()));
            dot.setOutlineColor(sf::Color::Black);
            dot.setOutlineThickness(2.f);
            if (critter.isBurning())
            {
                dot.setOutlineColor(sf::Color(255, 140, 0));
                dot.setOutlineThickness(3.f);
            }
            else if (critter.isFrozen())
            {
                dot.setOutlineColor(sf::Color(150, 230, 255));
                dot.setOutlineThickness(3.f);
            }
            if (i == selectedCritter)
            {
                dot.setOutlineColor(sf::Color::White);
                dot.setOutlineThickness(3.f);
            }
            window.draw(dot);

            float fraction = static_cast<float>(critter.getHitPoints()) /
                             static_cast<float>(game.getCritterMaxHitPoints(i));
            float barW = std::max(14.f, 26.f * scale);
            rect(cx - barW / 2.f, cy - radius - 9.f, barW, 4.f, sf::Color(60, 0, 0));
            rect(cx - barW / 2.f, cy - radius - 9.f, barW * fraction, 4.f, sf::Color(60, 230, 60));
        }

        coverAroundMapArea();
        drawPlayTop();
        drawSelectedTower(selectedIndex);
        drawPlayPanels();
    }

    // Coins, lives, wave number and the last message.
    void drawPlayTop()
    {
        text("Coins: " + std::to_string(game.getCoins()), 20.f, 12.f, 24, sf::Color(250, 210, 80));
        text("Lives: " + std::to_string(game.getLives()), 220.f, 12.f, 24, sf::Color(240, 110, 110));
        text("Wave " + std::to_string(game.getWave()) + "/" + std::to_string(Game::MAX_WAVES),
             420.f, 12.f, 24);
        text("Map: " + playName, PANEL_X, 18.f, 18, sf::Color(170, 170, 170));
        text(game.getMessage(), 20.f, 56.f, 17, sf::Color(200, 220, 255));
    }

    // The selected tower, under the map: statistics, strategy, effects and prices.
    void drawSelectedTower(int selectedIndex)
    {
        float y = MAP_AREA_Y + MAP_AREA_H + 12.f;
        if (selectedIndex < 0)
        {
            text("Click a green cell to build the chosen tower, or a tower to select it.", 20.f, y, 15,
                 sf::Color(170, 170, 170));
        }
        else
        {
            const Tower& t = *game.getPlacedTower(selectedIndex).tower;
            text(t.getName() + "  Lv " + std::to_string(t.getLevel()) +
                 "  Power " + std::to_string(t.getPower()) + "  Range " + oneDecimal(t.getRange()) +
                 "  Rate " + oneDecimal(t.getRateOfFire()) + "/s",
                 20.f, y, 16);
            text("Targeting [T]: " + t.getStrategy()->getName(), 20.f, y + 22.f, 15, sf::Color(250, 210, 80));
            std::string effects = t.getEffects();
            text("Effects: " + (effects.empty() ? std::string("none") : effects),
                 20.f, y + 42.f, 15, sf::Color(150, 230, 255));
            std::string upgrade = t.getLevel() >= t.getMaxLevel()
                ? std::string("[U] max level")
                : "[U] level up $" + std::to_string(t.getUpgradeCost());
            text(upgrade + "   [S] sell $" + std::to_string(t.getRefundValue()), 20.f, y + 62.f, 15);
            text("Add: [P] " + Game::effectName(Game::SPLASH) + " $" + std::to_string(Game::effectCost(Game::SPLASH)) +
                 "  [B] " + Game::effectName(Game::BURNING) + " $" + std::to_string(Game::effectCost(Game::BURNING)) +
                 "  [F] " + Game::effectName(Game::FREEZING) + " $" + std::to_string(Game::effectCost(Game::FREEZING)),
                 20.f, y + 82.f, 15);
        }
        text("[SPACE] start wave   [R] restart   [ESC] back to " + std::string(playFromEditor ? "the editor" : "the menu"),
             20.f, y + 120.f, 14, sf::Color(170, 170, 170));
    }

    // The panels on the right: the towers, the inspected critter and the next waves.
    void drawPlayPanels()
    {
        // ---- the three kinds of towers, with their characteristics
        text("Towers (keys 1, 2, 3 choose what to build)", PANEL_X, 100.f, 17, sf::Color(250, 210, 80));
        for (int type = 0; type < 3; ++type)
        {
            Game::TowerInfo info = Game::towerInfo(type);
            float y = 126.f + type * 44.f;
            bool chosen = (type == selectedType);
            if (chosen)
                rect(PANEL_X - 8.f, y - 3.f, 370.f, 42.f, sf::Color(60, 70, 90));
            text("[" + std::to_string(type + 1) + "] " + info.name + "   $" + std::to_string(info.cost),
                 PANEL_X, y, 15, towerColor(type));
            text("Power " + std::to_string(info.power) + "  Range " + oneDecimal(info.range) +
                 "  Rate " + oneDecimal(info.rateOfFire) + "/s  Refund $" + std::to_string(info.refund),
                 PANEL_X, y + 20.f, 13, sf::Color(190, 190, 190));
        }
        text(Game::towerInfo(selectedType).description, PANEL_X, 262.f, 13, sf::Color(150, 150, 150));

        // ---- the critter being inspected
        text("Critter (click one on the path)", PANEL_X, 292.f, 17, sf::Color(250, 210, 80));
        if (selectedCritter >= 0 && selectedCritter < game.getCritterCount())
        {
            const Critter& c = game.getCritter(selectedCritter);
            int status = game.getCritterStatus(selectedCritter);
            std::string state = "Walking";
            if (status == Game::KILLED)       state = "Killed";
            else if (status == Game::ESCAPED) state = "Escaped";
            else if (!game.isCritterOnMap(selectedCritter)) state = "Waiting to enter the map";
            else if (c.isBurning())           state = "Burning";
            else if (c.isFrozen())            state = "Frozen";

            text(c.getKind() + "  (level " + std::to_string(c.getLevel()) + ")", PANEL_X, 318.f, 16,
                 critterColor(c.getKind()));
            text("Hit points: " + std::to_string(c.getHitPoints()) + " / " +
                 std::to_string(game.getCritterMaxHitPoints(selectedCritter)), PANEL_X, 340.f, 14);
            text("Strength: " + std::to_string(c.getStrength()) + "   Speed: " + oneDecimal(c.getSpeed()) +
                 "   Reward: $" + std::to_string(c.getReward()), PANEL_X, 360.f, 14);
            text("Status: " + state, PANEL_X, 380.f, 14, sf::Color(200, 220, 255));
        }
        else
        {
            text("Click a critter on the path to see its characteristics.", PANEL_X, 320.f, 13,
                 sf::Color(150, 150, 150));
        }

        // ---- the critters of the coming waves
        text("Next waves", PANEL_X, 420.f, 17, sf::Color(250, 210, 80));
        int first = game.getState() == Game::WAVE_RUNNING ? game.getWave() + 1 : game.getWave();
        float y = 446.f;
        for (int wave = first; wave < first + 3 && wave <= Game::MAX_WAVES; ++wave)
        {
            std::vector<Game::WaveSummary> lines = game.getWavePreview(wave);
            text("Wave " + std::to_string(wave), PANEL_X, y, 15, sf::Color(200, 220, 255));
            y += 20.f;
            for (std::size_t i = 0; i < lines.size(); ++i)
            {
                const Game::WaveSummary& s = lines[i];
                text(std::to_string(s.count) + " x " + s.kind + "   HP " + std::to_string(s.hitPoints) +
                     "   Str " + std::to_string(s.strength) + "   Spd " + oneDecimal(s.speed) +
                     "   $" + std::to_string(s.reward),
                     PANEL_X + 10.f, y, 13, critterColor(s.kind));
                y += 17.f;
            }
            y += 8.f;
        }
        if (first > Game::MAX_WAVES)
            text("That was the last wave.", PANEL_X, 446.f, 14, sf::Color(150, 150, 150));
    }
};
} // namespace

// main() creates the window and runs the loop: every frame it passes the
// events to App, lets it update the game and draws the current screen.
int main()
{
    sf::RenderWindow window(sf::VideoMode({WINDOW_W, WINDOW_H}), "Tower Defense");
    window.setFramerateLimit(60);

    sf::Font font;
    const bool hasFont = loadSystemFont(font);

    App app(window, font, hasFont);

    while (window.isOpen())
    {
        while (const std::optional<sf::Event> event = window.pollEvent())
            app.handle(*event);
        app.update();
        app.draw();
    }
    return 0;
}
