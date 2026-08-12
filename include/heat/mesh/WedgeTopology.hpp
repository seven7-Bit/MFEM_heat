#ifndef HEAT_MESH_WEDGE_TOPOLOGY_HPP
#define HEAT_MESH_WEDGE_TOPOLOGY_HPP

#include "heat/input/InputData.hpp"

#include <array>
#include <cstddef>

namespace heat {

// These indices are MFEM's reference-wedge local vertex indices. InputData
// uses the identical v0, v1, v2, v3, v4, v5 order, so no volume reordering is
// allowed or required before constructing an MFEM wedge.
enum class WedgeFace {
    Bottom = 0,
    Top = 1,
    Side1 = 2,
    Side2 = 3,
    Side3 = 4
};

struct WedgeFaceDefinition {
    FaceType type;
    std::array<std::size_t, 4> localVertexIndices;
    std::size_t vertexCount;
};

// The five faces are in MFEM outward orientation:
// bottom (0,2,1), top (3,4,5), side1 (0,1,4,3),
// side2 (1,2,5,4), side3 (2,0,3,5).
const std::array<WedgeFaceDefinition, 5>& mfemWedge6Faces();

// Direct copy: input v0..v5 already maps to MFEM local vertices 0..5.
std::array<Id, 6> mfemWedge6VertexIds(const WedgeElement& element);

// Returns the vertex IDs in MFEM's outward orientation for the specified
// wedge face. For a triangle, the final array entry is zero and vertexCount
// from mfemWedge6Faces() is 3.
std::array<Id, 4> mfemOrientedWedgeFaceVertexIds(const WedgeElement& element,
                                                  WedgeFace face);

} // namespace heat

#endif
