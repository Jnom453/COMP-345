#ifndef MAP_EDITOR_H
#define MAP_EDITOR_H

#include <string>

#include "Map.h"

/**
 * @file MapEditor.h
 * @brief The logic of the map editor (no graphics).
 */

/**
 * @brief Lets the user build a map cell by cell, check it and save it.
 *
 * The editor follows the project rules for maps: the user chooses the size,
 * the entry, the exit, and which cells are path or scenery; a map can be
 * played only when it is valid (an entry and an exit joined by path cells).
 *
 * MapEditor has no graphics. game_main.cpp draws the editor window and turns
 * clicks and key presses into calls on this class, the same way it does for
 * Game. Every function that can fail sets a message for the user.
 */
class MapEditor
{
public:
    /** @brief What a click paints. */
    enum Tool
    {
        SCENERY_TOOL = 0, /**< Scenery: towers can be placed here. */
        PATH_TOOL = 1,    /**< Path: critters walk here. */
        ENTRY_TOOL = 2,   /**< The entry point (there is only one). */
        EXIT_TOOL = 3     /**< The exit point (there is only one). */
    };

    /**
     * @brief Starts with a blank map (all scenery).
     * @param width  Number of columns, between Map::MIN_SIZE and Map::MAX_SIZE.
     * @param height Number of rows, between Map::MIN_SIZE and Map::MAX_SIZE.
     */
    MapEditor(int width = 12, int height = 10);

    /** @brief Starts from an existing map, to change it. */
    explicit MapEditor(const Map& map);

    /** @brief Returns the map being edited. */
    const Map& getMap() const;

    /** @brief Chooses what the next clicks paint. */
    void setTool(Tool tool);
    /** @brief Returns the chosen tool. */
    Tool getTool() const;

    /**
     * @brief Paints one cell with the chosen tool.
     *
     * Painting the entry or the exit on a scenery cell makes the cell a path
     * cell first. A new entry (or exit) replaces the old one. The entry and
     * the exit cannot be painted over each other.
     *
     * @return true if the cell changed.
     */
    bool paint(int row, int column);

    /**
     * @brief Changes the size of the map, keeping the cells that still fit.
     *
     * An entry or exit that falls outside the new size is removed.
     *
     * @return true if the size changed (it stays between Map::MIN_SIZE and Map::MAX_SIZE).
     */
    bool resize(int width, int height);

    /** @brief Turns every cell back to scenery (same size). */
    void clear();

    /** @brief Tells whether the map can be played (Map::isValid()). */
    bool isValid() const;

    /**
     * @brief Explains why the map is not valid.
     * @return A sentence for the user, or an empty text if the map is valid.
     */
    std::string getProblem() const;

    /**
     * @brief Saves the map as maps/<name>.map (see MapFile).
     * @param name Name typed by the user (cleaned with MapFile::cleanName()).
     * @return true if the map was saved. The message tells what happened.
     */
    bool save(const std::string& name);

    /**
     * @brief Replaces the map by one read from a file.
     * @param file Path of the map file.
     * @return true if the map was loaded.
     */
    bool load(const std::string& file);

    /** @brief Returns the last message for the user. */
    const std::string& getMessage() const;

private:
    Map map;
    Tool tool;
    std::string message;
};

#endif
