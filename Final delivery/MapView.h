#ifndef MAP_VIEW_H
#define MAP_VIEW_H

#include <algorithm>
#include <cmath>

/**
 * @file MapView.h
 * @brief Where a map is drawn in the window, and how a click becomes a cell.
 */

/**
 * @brief Fits a map of any size into a rectangle of the window.
 *
 * Maps can have from 3 to 30 rows or columns, so the size of a cell on the
 * screen is not fixed. MapView works out the size of a cell so that the whole
 * map fits in the given area, and converts between cells and pixels. It has
 * no SFML code, so it can be tested from the console.
 *
 * Cells are addressed by (row, column); the pixel position of a cell is the
 * position of its top left corner.
 */
struct MapView
{
    float x;       /**< Pixel position of the left side of the map. */
    float y;       /**< Pixel position of the top of the map. */
    float cell;    /**< Side of one cell, in pixels. */
    int rows;      /**< Number of rows of the map. */
    int columns;   /**< Number of columns of the map. */

    /**
     * @brief Chooses the biggest cell size that lets the map fit in the area.
     *
     * The map is centred horizontally in the area and starts at its top.
     *
     * @param columns Number of columns of the map.
     * @param rows    Number of rows of the map.
     * @param areaX   Left side of the area, in pixels.
     * @param areaY   Top of the area, in pixels.
     * @param areaW   Width of the area, in pixels.
     * @param areaH   Height of the area, in pixels.
     * @param maxCell Biggest allowed side of a cell (so small maps are not huge).
     */
    static MapView fit(int columns, int rows, float areaX, float areaY,
                       float areaW, float areaH, float maxCell)
    {
        MapView view;
        view.rows = rows;
        view.columns = columns;
        float byWidth = areaW / static_cast<float>(columns);
        float byHeight = areaH / static_cast<float>(rows);
        view.cell = std::floor(std::min(std::min(byWidth, byHeight), maxCell));
        if (view.cell < 1.f)
            view.cell = 1.f;
        view.x = areaX + std::floor((areaW - view.cell * static_cast<float>(columns)) / 2.f);
        view.y = areaY;
        return view;
    }

    /** @brief Pixel x of the centre of a column (the column can be fractional). */
    float centerX(double column) const { return x + (static_cast<float>(column) + 0.5f) * cell; }
    /** @brief Pixel y of the centre of a row (the row can be fractional). */
    float centerY(double row) const { return y + (static_cast<float>(row) + 0.5f) * cell; }

    /**
     * @brief Finds the cell under a pixel.
     * @param px     Pixel x (for example the position of a mouse click).
     * @param py     Pixel y.
     * @param row    Receives the row.
     * @param column Receives the column.
     * @return true if the pixel is inside the map.
     */
    bool cellAt(float px, float py, int& row, int& column) const
    {
        float fx = (px - x) / cell;
        float fy = (py - y) / cell;
        if (fx < 0.f || fy < 0.f)
            return false;
        column = static_cast<int>(fx);
        row = static_cast<int>(fy);
        return row < rows && column < columns;
    }

    /**
     * @brief Converts a pixel to a position in cell units, where the centre of
     *        the cell (row, column) is exactly (row, column).
     *
     * This is the same unit as Game::getCritterLocation(), so a click can be
     * compared with the position of a critter.
     */
    void toCellUnits(float px, float py, double& row, double& column) const
    {
        column = static_cast<double>((px - x) / cell) - 0.5;
        row = static_cast<double>((py - y) / cell) - 0.5;
    }
};

#endif
