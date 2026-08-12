#include "heat/mesh/MfemMeshBuilder.hpp"

#include "heat/input/InputLoader.hpp"

#include <limits>
#include <sstream>
#include <string>

namespace heat {
namespace {

int checkedCount(std::size_t count, const std::string& objectName)
{
    if (count > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        throw InputError(objectName + ": count exceeds MFEM's integer index range");
    }
    return static_cast<int>(count);
}

int checkedVertexIndex(std::size_t index)
{
    if (index > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        throw InputError("vertex internal index exceeds MFEM's integer index range");
    }
    return static_cast<int>(index);
}

std::string elementOrientationError(const InputData& data, int count,
                                    const std::string& stage)
{
    std::ostringstream output;
    output << "elements.csv: field 'element_id': external IDs ";
    for (std::size_t index = 0; index < data.elements.size(); ++index) {
        if (index != 0) {
            output << ',';
        }
        output << data.elements[index].id;
    }
    output << ": MFEM found " << count << " incorrectly oriented volume element(s) "
           << stage << "; automatic correction is disabled";
    return output.str();
}

std::string boundaryOrientationError(const InputData& data, int count,
                                     const std::string& stage)
{
    std::ostringstream output;
    output << "boundary_faces.csv: field 'boundary_face_id': external IDs ";
    for (std::size_t index = 0; index < data.boundaryFaces.size(); ++index) {
        if (index != 0) {
            output << ',';
        }
        output << data.boundaryFaces[index].id;
    }
    output << ": MFEM found " << count << " incorrectly oriented boundary element(s) "
           << stage << "; automatic correction is disabled";
    return output.str();
}

void rejectWrongOrientation(mfem::Mesh& mesh, const InputData& data,
                            const std::string& stage)
{
    const int wrongElements = mesh.CheckElementOrientation(false);
    if (wrongElements != 0) {
        throw InputError(elementOrientationError(data, wrongElements, stage));
    }

    const int wrongBoundaryElements = mesh.CheckBdrElementOrientation(false);
    if (wrongBoundaryElements != 0) {
        throw InputError(boundaryOrientationError(data, wrongBoundaryElements, stage));
    }
}

} // namespace

std::unique_ptr<mfem::Mesh> buildMfemMesh(const InputData& data)
{
    const int vertexCount = checkedCount(data.vertices.size(), "vertices.csv");
    const int elementCount = checkedCount(data.elements.size(), "elements.csv");
    const int boundaryCount = checkedCount(data.boundaryFaces.size(),
                                           "boundary_faces.csv");

    std::unique_ptr<mfem::Mesh> mesh(
        new mfem::Mesh(3, vertexCount, elementCount, boundaryCount, 3));

    for (std::size_t index = 0; index < data.vertices.size(); ++index) {
        const Vertex& vertex = data.vertices[index];
        const double coordinates[3] = {vertex.x, vertex.y, vertex.z};
        mesh->AddVertex(coordinates);
    }

    for (std::size_t elementIndex = 0; elementIndex < data.elements.size();
         ++elementIndex) {
        const WedgeElement& element = data.elements[elementIndex];
        int vertices[6];
        for (std::size_t localIndex = 0; localIndex < element.vertexIds.size();
             ++localIndex) {
            const std::size_t internalIndex =
                data.vertexIndex.find(element.vertexIds[localIndex])->second;
            vertices[localIndex] = checkedVertexIndex(internalIndex);
        }
        const int attribute =
            data.materialDomainAttribute.find(element.materialId)->second;
        mesh->AddWedge(vertices, attribute);
    }

    for (std::size_t boundaryIndex = 0;
         boundaryIndex < data.boundaryFaces.size(); ++boundaryIndex) {
        const BoundaryFace& boundaryFace = data.boundaryFaces[boundaryIndex];
        int vertices[4] = {0, 0, 0, 0};
        const std::size_t vertexCountForFace =
            boundaryFace.type == FaceType::Triangle3 ? 3 : 4;
        for (std::size_t localIndex = 0; localIndex < vertexCountForFace;
             ++localIndex) {
            vertices[localIndex] = checkedVertexIndex(
                boundaryFace.mfemOrientedVertexIndices[localIndex]);
        }
        const int attribute = data.boundaryConditionBoundaryAttribute.find(
            boundaryFace.boundaryConditionId)->second;
        if (boundaryFace.type == FaceType::Triangle3) {
            mesh->AddBdrTriangle(vertices, attribute);
        } else {
            mesh->AddBdrQuad(vertices, attribute);
        }
    }

    // MFEM 4.9's FinalizeMesh(..., false) still invokes its boundary check
    // with the default fix_it=true internally. Check first so invalid input is
    // rejected before MFEM has any opportunity to alter boundary ordering.
    mesh->FinalizeTopology();
    rejectWrongOrientation(*mesh, data, "before FinalizeMesh");

    mesh->FinalizeMesh(0, false);
    rejectWrongOrientation(*mesh, data, "after FinalizeMesh");

    return mesh;
}

} // namespace heat
