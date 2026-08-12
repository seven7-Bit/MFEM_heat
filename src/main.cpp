#include "heat/input/InputLoader.hpp"
#include "heat/mesh/MfemGeometryValidator.hpp"
#include "heat/mesh/MfemMeshBuilder.hpp"

#include <exception>
#include <iostream>

int main(int argc, char* argv[])
{
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <input-directory>\n";
        return 2;
    }

    try {
        const heat::InputData data = heat::loadInputDirectory(argv[1]);
        std::cout << "Loaded input: "
                  << data.vertices.size() << " vertices, "
                  << data.elements.size() << " elements, "
                  << data.materials.size() << " materials, "
                  << data.boundaryFaces.size() << " boundary faces, "
                  << data.boundaryConditions.size() << " boundary conditions\n";
        std::cout << "MFEM mappings: "
                  << data.vertexIndex.size() << " vertex indices, "
                  << data.materialDomainAttribute.size() << " domain attributes, "
                  << data.boundaryConditionBoundaryAttribute.size()
                  << " boundary attributes\n";
        const std::unique_ptr<mfem::Mesh> mesh = heat::buildMfemMesh(data);
        std::cout << "MFEM mesh: " << mesh->GetNV() << " vertices, "
                  << mesh->GetNE() << " elements, " << mesh->GetNBE()
                  << " boundary elements\n";
        const std::vector<heat::ElementGeometryReport> geometryReports =
            heat::validateMfemMeshGeometry(*mesh, data);
        for (std::size_t index = 0; index < geometryReports.size(); ++index) {
            const heat::ElementGeometryReport& report = geometryReports[index];
            std::cout << "Element " << report.elementId
                      << " geometry: min det(J)="
                      << report.minimumJacobianDeterminant
                      << ", volume=" << report.volume << '\n';
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Input error: " << error.what() << '\n';
        return 1;
    }
}
