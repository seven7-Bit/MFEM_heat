#ifndef HEAT_MESH_MFEM_GEOMETRY_VALIDATOR_HPP
#define HEAT_MESH_MFEM_GEOMETRY_VALIDATOR_HPP

#include "heat/input/InputData.hpp"

#include <mfem/mesh/mesh.hpp>

#include <vector>

namespace heat {

struct GeometryValidationOptions {
    GeometryValidationOptions();

    int wedgeIntegrationOrder;
    double relativeJacobianTolerance;
    double relativeVolumeTolerance;
};

struct ElementGeometryReport {
    Id elementId;
    double characteristicLength;
    double minimumJacobianDeterminant;
    double volume;
    double jacobianTolerance;
    double volumeTolerance;
};

std::vector<ElementGeometryReport> validateMfemMeshGeometry(
    mfem::Mesh& mesh, const InputData& data,
    const GeometryValidationOptions& options = GeometryValidationOptions());

} // namespace heat

#endif
