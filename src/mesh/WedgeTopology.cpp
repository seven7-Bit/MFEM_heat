#include "heat/mesh/WedgeTopology.hpp"

namespace heat {

const std::array<WedgeFaceDefinition, 5>& mfemWedge6Faces()
{
    static const std::array<WedgeFaceDefinition, 5> faces = {{
        {FaceType::Triangle3,      {{0, 2, 1, 0}}, 3},
        {FaceType::Triangle3,      {{3, 4, 5, 0}}, 3},
        {FaceType::Quadrilateral4, {{0, 1, 4, 3}}, 4},
        {FaceType::Quadrilateral4, {{1, 2, 5, 4}}, 4},
        {FaceType::Quadrilateral4, {{2, 0, 3, 5}}, 4}
    }};
    return faces;
}

std::array<Id, 6> mfemWedge6VertexIds(const WedgeElement& element)
{
    return element.vertexIds;
}

std::array<Id, 4> mfemOrientedWedgeFaceVertexIds(const WedgeElement& element,
                                                  WedgeFace face)
{
    const WedgeFaceDefinition& definition =
        mfemWedge6Faces()[static_cast<std::size_t>(face)];
    std::array<Id, 4> result = {{0, 0, 0, 0}};
    for (std::size_t i = 0; i < definition.vertexCount; ++i) {
        result[i] = element.vertexIds[definition.localVertexIndices[i]];
    }
    return result;
}

} // namespace heat
