#include "MapFile.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

const std::string MapFile::DIRECTORY = "maps";
const std::string MapFile::EXTENSION = ".map";

std::string MapFile::cleanName(const std::string& name)
{
    std::string clean;
    for (std::size_t i = 0; i < name.size() && clean.size() < 24; ++i)
    {
        unsigned char c = static_cast<unsigned char>(name[i]);
        if (std::isalnum(c) || c == '-' || c == '_')
        {
            clean += static_cast<char>(c);
        }
    }
    return clean;
}

std::string MapFile::pathFor(const std::string& name)
{
    return DIRECTORY + "/" + name + EXTENSION;
}

bool MapFile::save(const Map& map, const std::string& file, std::string& error)
{
    if (!map.isValid())
    {
        error = "Only a valid map can be saved (it needs an entry and an exit joined by path cells).";
        return false;
    }

    // Create the folder of the file if it does not exist yet.
    std::error_code problem;
    fs::path folder = fs::path(file).parent_path();
    if (!folder.empty())
    {
        fs::create_directories(folder, problem);
    }

    std::ofstream out(file);
    if (!out)
    {
        error = "Cannot write the file " + file + ".";
        return false;
    }

    out << "TDMAP 1\n";
    out << map.getWidth() << " " << map.getHeight() << "\n";
    for (int row = 0; row < map.getHeight(); ++row)
    {
        for (int column = 0; column < map.getWidth(); ++column)
        {
            switch (map.getCellType(row, column))
            {
            case PATH:  out << '#'; break;
            case ENTRY: out << 'E'; break;
            case EXIT:  out << 'X'; break;
            default:    out << '.'; break;
            }
        }
        out << "\n";
    }

    if (!out)
    {
        error = "Writing the file " + file + " failed.";
        return false;
    }
    return true;
}

bool MapFile::load(const std::string& file, Map& map, std::string& error)
{
    std::ifstream in(file);
    if (!in)
    {
        error = "Cannot open the file " + file + ".";
        return false;
    }

    std::string word;
    int version = 0;
    in >> word >> version;
    if (!in || word != "TDMAP" || version != 1)
    {
        error = "This is not a map file (it must start with \"TDMAP 1\").";
        return false;
    }

    int width = 0;
    int height = 0;
    in >> width >> height;
    if (!in || width < Map::MIN_SIZE || width > Map::MAX_SIZE ||
        height < Map::MIN_SIZE || height > Map::MAX_SIZE)
    {
        error = "The size of the map must be between " + std::to_string(Map::MIN_SIZE) +
                " and " + std::to_string(Map::MAX_SIZE) + ".";
        return false;
    }

    Map loaded(width, height);
    int entryRow = -1, entryColumn = -1, exitRow = -1, exitColumn = -1;
    int entries = 0, exits = 0;

    for (int row = 0; row < height; ++row)
    {
        std::string line;
        in >> line; // a row has no spaces, so reading a word reads the row
        if (!in || static_cast<int>(line.size()) != width)
        {
            error = "Row " + std::to_string(row + 1) + " does not have " +
                    std::to_string(width) + " cells.";
            return false;
        }
        for (int column = 0; column < width; ++column)
        {
            switch (line[column])
            {
            case '.':
                break;
            case '#':
                loaded.setCell(row, column, PATH);
                break;
            case 'E':
                loaded.setCell(row, column, PATH);
                entryRow = row; entryColumn = column; ++entries;
                break;
            case 'X':
                loaded.setCell(row, column, PATH);
                exitRow = row; exitColumn = column; ++exits;
                break;
            default:
                error = "Unknown symbol '" + std::string(1, line[column]) + "' in row " +
                        std::to_string(row + 1) + ".";
                return false;
            }
        }
    }

    if (entries != 1 || exits != 1)
    {
        error = "A map needs exactly one entry (E) and one exit (X).";
        return false;
    }
    loaded.setEntry(entryRow, entryColumn);
    loaded.setExit(exitRow, exitColumn);

    if (!loaded.isValid())
    {
        error = "The entry and the exit are not joined by path cells.";
        return false;
    }

    map = loaded;
    return true;
}

std::vector<std::string> MapFile::list(const std::string& directory)
{
    std::vector<std::string> names;

    std::error_code problem;
    if (!fs::is_directory(directory, problem))
    {
        return names;
    }

    for (const fs::directory_entry& entry : fs::directory_iterator(directory, problem))
    {
        if (entry.is_regular_file() && entry.path().extension() == EXTENSION)
        {
            names.push_back(entry.path().stem().string());
        }
    }
    std::sort(names.begin(), names.end());
    return names;
}
