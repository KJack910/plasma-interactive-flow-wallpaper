#include "meshgeometry.h"
#include "meshquality.h"
#include "meshvisibility.h"

#include <array>
#include <cstring>
#include <iostream>
#include <utility>

int main()
{
    // A row block must start on the same strip parity and omit the joins at
    // the two ends. Compare the selected indices with a standalone subgrid.
    constexpr int columns = 5, firstStrip = 16, strips = 32;
    const auto full = XmbMesh::gridIndices(columns, 64, 0, columns - 1);
    const auto subgrid = XmbMesh::gridIndices(columns, strips + 1, 0, columns - 1);
    const int stride = XmbMesh::gridStripStride(columns);
    if (strips * stride - 2 != int(subgrid.size()))
        return 8;
    for (std::size_t i = 0; i < subgrid.size(); ++i)
        if (full[firstStrip * stride + i] != subgrid[i] + firstStrip * columns)
            return 9;

    std::size_t checked = 0;
    for (int quality = 0; quality <= XmbQuality::maximum; ++quality)
    {
        for (double span : {1.0, 4480.0 / 1920.0, 20.0})
        {
            const int nx = XmbMesh::horizontalResolution(XmbQuality::resolution(quality), span);
                const int ny = XmbQuality::verticalResolution(quality);
                const auto vertices = XmbMesh::gridVertices(nx, ny);
                if (vertices.size() != std::size_t(nx) * ny * 2)
                    return 1;
                std::vector<float> legacy;
                for (int y = 0; y < ny - 1; ++y)
                {
                    for (int x = 0; x < nx; ++x)
                    {
                        const float fx = (float(x) / float(nx - 1)) * 2.f - 1.f;
                        legacy.push_back(fx);
                        legacy.push_back((float(y + 1) / float(ny - 1)) * 2.f - 1.f);
                        legacy.push_back(fx);
                        legacy.push_back((float(y) / float(ny - 1)) * 2.f - 1.f);
                    }
                }
                for (auto [first, last] : {std::pair{0, nx - 1}, std::pair{0, 1},
                                          std::pair{nx - 2, nx - 1}, std::pair{nx / 3, nx / 2}})
                {
                    const auto indices = XmbMesh::gridIndices(nx, ny, first, last);
                    const auto compact = XmbMesh::gridVertices(nx, ny, first, last);
                    const int compactColumns = last - first + 1;
                    if (compact.size() != std::size_t(compactColumns) * ny * 2)
                        return 5;
                    for (int row = 0; row < ny; ++row) {
                        for (int column = 0; column < compactColumns; ++column) {
                            const std::size_t compactOffset = (std::size_t(row) * compactColumns + column) * 2;
                            const std::size_t fullOffset = (std::size_t(row) * nx + first + column) * 2;
                            if (std::memcmp(compact.data() + compactOffset, vertices.data() + fullOffset,
                                            2 * sizeof(float)) != 0)
                                return 6;
                        }
                    }
                    const auto compactIndices = XmbMesh::gridIndices(compactColumns, ny, 0, compactColumns - 1);
                    if (compactIndices.size() != indices.size())
                        return 7;
                    std::vector<std::uint32_t> oldIndices;
                    for (int strip = 0; strip < ny - 1; ++strip)
                    {
                        const auto base = std::uint32_t(strip * nx * 2);
                        if (strip > 0)
                        {
                            oldIndices.push_back(oldIndices.back());
                            oldIndices.push_back(base + std::uint32_t(first * 2));
                        }
                        for (int x = first; x <= last; ++x)
                        {
                            oldIndices.push_back(base + std::uint32_t(x * 2));
                            oldIndices.push_back(base + std::uint32_t(x * 2 + 1));
                        }
                    }
                    if (indices.size() != oldIndices.size())
                        return 2;
                    for (std::size_t i = 0; i < indices.size(); ++i)
                    {
                        const auto current = std::size_t(indices[i]) * 2;
                        const auto previous = std::size_t(oldIndices[i]) * 2;
                        if (current + 1 >= vertices.size() || previous + 1 >= legacy.size()
                            || std::memcmp(vertices.data() + current, legacy.data() + previous,
                                           2 * sizeof(float)) != 0)
                        {
                            std::cerr << "Mesh mismatch: " << nx << 'x' << ny << " index " << i << '\n';
                            return 3;
                        }
                        ++checked;
                    }
                }
                if (!XmbMesh::gridIndices(nx, ny, -1, -1).empty())
                    return 4;
        }
    }
    const int nx = XmbMesh::horizontalResolution(440, 4480.0 / 1920.0);
    const int ny = XmbQuality::verticalResolution(5);
    const auto before = std::size_t(nx) * (ny - 1) * 2 * 2 * sizeof(float);
    const auto after = XmbMesh::gridVertices(nx, ny).size() * sizeof(float);
    std::cout << "Identical indexed coordinates: " << checked
              << "; Extreme+ VBO bytes/output: " << before << " -> " << after << '\n';
}
