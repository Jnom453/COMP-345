#ifndef MAP_FILE_H
#define MAP_FILE_H

#include <string>
#include <vector>

#include "Map.h"

/**
 * @file MapFile.h
 * @brief Saving, loading and listing map files.
 */

/**
 * @brief Reads and writes maps as small text files.
 *
 * A map file looks like this (the picture is the grid, row by row):
 *
 *     TDMAP 1
 *     8 4
 *     ........
 *     E######.
 *     .....#X.
 *     ........
 *
 * where '.' is scenery, '#' is a path cell, 'E' is the entry and 'X' is the
 * exit. The first line is a fixed word and a version number, the second line
 * is the width and the height.
 *
 * Only valid maps (see Map::isValid()) are saved or loaded, so every map in a
 * file can be played. All the functions are static; they report a problem in
 * an error text instead of stopping the program.
 */
class MapFile
{
public:
    /** @brief The folder where the game looks for maps, relative to where the game is started. */
    static const std::string DIRECTORY;
    /** @brief The extension of a map file, with the dot. */
    static const std::string EXTENSION;

    /**
     * @brief Keeps only letters, digits, '-' and '_' of a map name.
     * @param name Text typed by the player.
     * @return The cleaned name, at most 24 characters, possibly empty.
     */
    static std::string cleanName(const std::string& name);

    /** @brief Returns the file path of a map name, for example "maps/spiral.map". */
    static std::string pathFor(const std::string& name);

    /**
     * @brief Writes a map to a file, creating the folder if needed.
     * @param map   The map to save. It must be valid.
     * @param file  The path of the file.
     * @param error Receives the reason when the function fails.
     * @return true if the file was written.
     */
    static bool save(const Map& map, const std::string& file, std::string& error);

    /**
     * @brief Reads a map from a file.
     *
     * Fails when the file does not exist, does not follow the format, has a
     * size outside Map::MIN_SIZE and Map::MAX_SIZE, or holds an invalid map.
     * On failure the map given is not changed.
     *
     * @param file  The path of the file.
     * @param map   Receives the loaded map.
     * @param error Receives the reason when the function fails.
     * @return true if the map was loaded.
     */
    static bool load(const std::string& file, Map& map, std::string& error);

    /**
     * @brief Lists the map files of a folder.
     * @param directory The folder to look in.
     * @return The names of the files that end with EXTENSION, without the
     *         folder or the extension, in alphabetical order. Empty if the
     *         folder does not exist.
     */
    static std::vector<std::string> list(const std::string& directory);
};

#endif
