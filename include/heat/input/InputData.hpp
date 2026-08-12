#ifndef HEAT_INPUT_INPUT_DATA_HPP
#define HEAT_INPUT_INPUT_DATA_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace heat {

typedef std::int64_t Id;

enum class ElementType { Wedge6 };
enum class FaceType { Triangle3, Quadrilateral4 };
enum class BoundaryConditionType { Dirichlet, Neumann, Robin };

struct OptionalDouble {
    OptionalDouble() : hasValue(false), value(0.0) {}
    explicit OptionalDouble(double input) : hasValue(true), value(input) {}

    bool hasValue;
    double value;
};

struct Vertex {
    Id id;
    std::size_t sourceLine;
    double x;
    double y;
    double z;
};

struct WedgeElement {
    Id id;
    std::size_t sourceLine;
    ElementType type;
    std::array<Id, 6> vertexIds;
    Id materialId;
};

struct Material {
    Id id;
    std::size_t sourceLine;
    double thermalConductivity;
    double density;
    double specificHeatCapacity;
};

struct BoundaryFace {
    Id id;
    std::size_t sourceLine;
    FaceType type;
    std::array<Id, 4> vertexIds;
    bool hasFourthVertex;
    Id boundaryConditionId;

    // Set after matching this CSV record to a unique exterior wedge face.
    std::size_t owningElementIndex;
    std::size_t owningWedgeFaceIndex;
    std::array<std::size_t, 4> mfemOrientedVertexIndices;
};

struct BoundaryCondition {
    Id id;
    std::size_t sourceLine;
    BoundaryConditionType type;
    OptionalDouble prescribedTemperature;
    OptionalDouble outwardHeatFlux;
    OptionalDouble heatTransferCoefficient;
    OptionalDouble ambientTemperature;
};

struct InputData {
    std::vector<Vertex> vertices;
    std::vector<WedgeElement> elements;
    std::vector<Material> materials;
    std::vector<BoundaryFace> boundaryFaces;
    std::vector<BoundaryCondition> boundaryConditions;

    // MFEM vertex index: external vertex_id -> [0, vertices.size()).
    std::unordered_map<Id, std::size_t> vertexIndex;
    std::unordered_map<Id, std::size_t> elementIndex;
    std::unordered_map<Id, std::size_t> materialIndex;
    std::unordered_map<Id, std::size_t> boundaryFaceIndex;
    std::unordered_map<Id, std::size_t> boundaryConditionIndex;

    // MFEM attributes are one-based. External IDs must never be used as
    // attributes because they may be sparse.
    std::unordered_map<Id, int> materialDomainAttribute;
    std::unordered_map<Id, int> boundaryConditionBoundaryAttribute;

    // Reverse lookup vectors use index 0 as a sentinel because MFEM
    // attributes begin at 1.
    std::vector<Id> materialIdByDomainAttribute;
    std::vector<Id> boundaryConditionIdByBoundaryAttribute;
};

} // namespace heat

#endif
