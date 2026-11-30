#include "MapEditor.h"

#include "MapFile.h"

MapEditor::MapEditor(int width, int height)
    : map(Map::MIN_SIZE, Map::MIN_SIZE), tool(PATH_TOOL)
{
    // Keep the size between the limits, then build the blank map.
    if (width < Map::MIN_SIZE) width = Map::MIN_SIZE;
    if (width > Map::MAX_SIZE) width = Map::MAX_SIZE;
    if (height < Map::MIN_SIZE) height = Map::MIN_SIZE;
    if (height > Map::MAX_SIZE) height = Map::MAX_SIZE;
    map = Map(width, height);
    message = "Paint the path, then the entry and the exit.";
}

MapEditor::MapEditor(const Map& existing)
    : map(existing), tool(PATH_TOOL), message("Editing a map.")
{
}

const Map& MapEditor::getMap() const { return map; }
void MapEditor::setTool(Tool newTool) { tool = newTool; }
MapEditor::Tool MapEditor::getTool() const { return tool; }
const std::string& MapEditor::getMessage() const { return message; }

bool MapEditor::paint(int row, int column)
{
    if (!map.isInside(row, column))
    {
        return false;
    }

    int current = map.getCellType(row, column);

    switch (tool)
    {
    case SCENERY_TOOL:
        if (current == SCENERY) return false;
        map.setCell(row, column, SCENERY); // clears the entry or exit if it was one
        return true;

    case PATH_TOOL:
        if (current == PATH) return false;
        map.setCell(row, column, PATH);
        return true;

    case ENTRY_TOOL:
        if (current == EXIT)
        {
            message = "That cell is the exit. Choose another cell for the entry.";
            return false;
        }
        if (current == ENTRY) return false;
        map.setCell(row, column, PATH);
        return map.setEntry(row, column);

    case EXIT_TOOL:
        if (current == ENTRY)
        {
            message = "That cell is the entry. Choose another cell for the exit.";
            return false;
        }
        if (current == EXIT) return false;
        map.setCell(row, column, PATH);
        return map.setExit(row, column);
    }
    return false;
}

bool MapEditor::resize(int width, int height)
{
    if (width < Map::MIN_SIZE || width > Map::MAX_SIZE ||
        height < Map::MIN_SIZE || height > Map::MAX_SIZE)
    {
        message = "The size must be between " + std::to_string(Map::MIN_SIZE) +
                  " and " + std::to_string(Map::MAX_SIZE) + ".";
        return false;
    }
    if (width == map.getWidth() && height == map.getHeight())
    {
        return false;
    }

    // Copy the cells that still fit into a new map of the new size.
    Map resized(width, height);
    for (int row = 0; row < height && row < map.getHeight(); ++row)
    {
        for (int column = 0; column < width && column < map.getWidth(); ++column)
        {
            int type = map.getCellType(row, column);
            if (type != SCENERY)
            {
                resized.setCell(row, column, PATH);
            }
        }
    }
    if (map.isInside(map.getEntryRow(), map.getEntryColumn()) &&
        resized.isInside(map.getEntryRow(), map.getEntryColumn()))
    {
        resized.setEntry(map.getEntryRow(), map.getEntryColumn());
    }
    if (map.isInside(map.getExitRow(), map.getExitColumn()) &&
        resized.isInside(map.getExitRow(), map.getExitColumn()))
    {
        resized.setExit(map.getExitRow(), map.getExitColumn());
    }

    map = resized;
    message = "Size: " + std::to_string(width) + " x " + std::to_string(height) + ".";
    return true;
}

void MapEditor::clear()
{
    map = Map(map.getWidth(), map.getHeight());
    message = "The map was cleared.";
}

bool MapEditor::isValid() const
{
    return map.isValid();
}

std::string MapEditor::getProblem() const
{
    if (map.getEntryRow() == -1)
    {
        return "The map has no entry point.";
    }
    if (map.getExitRow() == -1)
    {
        return "The map has no exit point.";
    }
    if (!map.isValid())
    {
        return "The entry and the exit are not joined by path cells.";
    }
    return "";
}

bool MapEditor::save(const std::string& name)
{
    std::string clean = MapFile::cleanName(name);
    if (clean.empty())
    {
        message = "Type a name (letters, digits, - and _).";
        return false;
    }

    std::string error;
    if (!MapFile::save(map, MapFile::pathFor(clean), error))
    {
        message = error;
        return false;
    }
    message = "Saved as " + MapFile::pathFor(clean) + ".";
    return true;
}

bool MapEditor::load(const std::string& file)
{
    Map loaded(Map::MIN_SIZE, Map::MIN_SIZE);
    std::string error;
    if (!MapFile::load(file, loaded, error))
    {
        message = error;
        return false;
    }
    map = loaded;
    message = "Loaded " + file + ".";
    return true;
}
