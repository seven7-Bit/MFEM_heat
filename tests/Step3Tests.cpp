#include "heat/input/InputLoader.hpp"
#include "heat/mesh/MfemGeometryValidator.hpp"
#include "heat/mesh/MfemMeshBuilder.hpp"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <unistd.h>

namespace {

const char* const kFileNames[] = {
    "vertices.csv", "elements.csv", "materials.csv",
    "boundary_faces.csv", "boundary_conditions.csv"
};

const char* verticesCsv()
{
    return "vertex_id,x,y,z\n"
           "1,0,0,0\n"
           "2,1,0,0\n"
           "3,0,1,0\n"
           "4,0,0,1\n"
           "5,1,0,1\n"
           "6,0,1,1\n";
}

const char* elementsCsv()
{
    return "element_id,element_type,v0_id,v1_id,v2_id,v3_id,v4_id,v5_id,material_id\n"
           "1,wedge6,1,2,3,4,5,6,1\n";
}

const char* materialsCsv()
{
    return "material_id,thermal_conductivity,density,specific_heat_capacity\n"
           "1,10,1000,1000\n";
}

const char* boundaryFacesCsv()
{
    return "boundary_face_id,face_type,v0_id,v1_id,v2_id,v3_id,boundary_condition_id\n"
           "1,triangle3,1,2,3,,1\n"
           "2,triangle3,4,5,6,,1\n"
           "3,quadrilateral4,1,2,5,4,1\n"
           "4,quadrilateral4,2,3,6,5,1\n"
           "5,quadrilateral4,3,1,4,6,1\n";
}

const char* boundaryConditionsCsv()
{
    return "boundary_condition_id,type,prescribed_temperature,outward_heat_flux,heat_transfer_coefficient,ambient_temperature\n"
           "1,robin,,,10,293.15\n";
}

class TestDirectory {
public:
    TestDirectory()
    {
        char pathTemplate[] = "/tmp/heat-step3-XXXXXX";
        char* created = ::mkdtemp(pathTemplate);
        if (created == NULL) {
            throw std::runtime_error("cannot create temporary test directory");
        }
        path_ = created;
        write("vertices.csv", verticesCsv());
        write("elements.csv", elementsCsv());
        write("materials.csv", materialsCsv());
        write("boundary_faces.csv", boundaryFacesCsv());
        write("boundary_conditions.csv", boundaryConditionsCsv());
    }

    ~TestDirectory()
    {
        for (std::size_t index = 0;
             index < sizeof(kFileNames) / sizeof(kFileNames[0]); ++index) {
            std::remove((path_ + "/" + kFileNames[index]).c_str());
        }
        ::rmdir(path_.c_str());
    }

    void write(const std::string& fileName, const std::string& contents)
    {
        std::ofstream output((path_ + "/" + fileName).c_str(),
                             std::ios::out | std::ios::trunc);
        if (!output) {
            throw std::runtime_error("cannot write temporary CSV file");
        }
        output << contents;
        if (!output) {
            throw std::runtime_error("failed writing temporary CSV file");
        }
    }

    const std::string& path() const { return path_; }

private:
    std::string path_;
};

int failures = 0;

class ScopedMfemOutputSilencer {
public:
    ScopedMfemOutputSilencer() : wasEnabled_(mfem::out.IsEnabled())
    {
        mfem::out.Disable();
    }

    ~ScopedMfemOutputSilencer()
    {
        if (wasEnabled_) {
            mfem::out.Enable();
        }
    }

private:
    bool wasEnabled_;
};

void check(bool condition, const std::string& message)
{
    if (!condition) {
        ++failures;
        std::cerr << "FAIL: " << message << '\n';
    }
}

void expectInputError(const std::string& name,
                      const std::function<void()>& operation,
                      std::initializer_list<const char*> fragments)
{
    try {
        operation();
        check(false, name + " did not throw InputError");
    } catch (const heat::InputError& error) {
        const std::string message = error.what();
        for (std::initializer_list<const char*>::const_iterator it = fragments.begin();
             it != fragments.end(); ++it) {
            check(message.find(*it) != std::string::npos,
                  name + " diagnostic missing '" + *it + "': " + message);
        }
    } catch (const std::exception& error) {
        check(false, name + " threw wrong exception: " + error.what());
    }
}

void testValidPipeline()
{
    const heat::InputData data = heat::loadInputDirectory("data/single_wedge");
    check(data.vertexIndex.at(1) == 0 && data.vertexIndex.at(6) == 5,
          "vertex IDs must map to contiguous zero-based indices");
    check(data.materialDomainAttribute.at(1) == 1 &&
          data.materialIdByDomainAttribute.at(1) == 1,
          "material attribute maps must be one-based and reversible");
    check(data.boundaryConditionBoundaryAttribute.at(1) == 1 &&
          data.boundaryConditionIdByBoundaryAttribute.at(1) == 1,
          "boundary attribute maps must be one-based and reversible");
    check(data.boundaryFaces[0].mfemOrientedVertexIndices ==
              std::array<std::size_t, 4>{{0, 2, 1, 0}},
          "bottom face must use MFEM outward orientation");

    const std::unique_ptr<mfem::Mesh> mesh = heat::buildMfemMesh(data);
    check(mesh->GetNV() == 6 && mesh->GetNE() == 1 && mesh->GetNBE() == 5,
          "MFEM mesh counts must match input");
    check(mesh->GetAttribute(0) == 1 && mesh->GetBdrAttribute(0) == 1,
          "MFEM mesh must use mapped attributes");
    check(mesh->CheckElementOrientation(false) == 0 &&
          mesh->CheckBdrElementOrientation(false) == 0,
          "valid mesh orientations must pass without repair");

    const std::vector<heat::ElementGeometryReport> reports =
        heat::validateMfemMeshGeometry(*mesh, data);
    check(reports.size() == 1, "one geometry report is required per element");
    check(std::fabs(reports[0].minimumJacobianDeterminant - 1.0) < 1.0e-14,
          "single_wedge min det(J) must be one");
    check(std::fabs(reports[0].volume - 0.5) < 1.0e-14,
          "single_wedge volume must be one half");
}

void testEmptyFieldAndZeroAreDistinct()
{
    TestDirectory directory;
    directory.write("boundary_conditions.csv",
        "boundary_condition_id,type,prescribed_temperature,outward_heat_flux,heat_transfer_coefficient,ambient_temperature\n"
        "1,robin,,,0,293.15\n");
    const heat::InputData data = heat::loadInputDirectory(directory.path());
    const heat::BoundaryCondition& condition = data.boundaryConditions[0];
    check(!condition.prescribedTemperature.hasValue &&
          !condition.outwardHeatFlux.hasValue,
          "empty CSV fields must remain empty");
    check(condition.heatTransferCoefficient.hasValue &&
          condition.heatTransferCoefficient.value == 0.0,
          "numeric zero must remain present");
}

void testSparseExternalIds()
{
    TestDirectory directory;
    directory.write("vertices.csv",
        "vertex_id,x,y,z\n10,0,0,0\n20,1,0,0\n30,0,1,0\n"
        "40,0,0,1\n50,1,0,1\n60,0,1,1\n");
    directory.write("materials.csv",
        "material_id,thermal_conductivity,density,specific_heat_capacity\n700,10,1000,1000\n");
    directory.write("boundary_conditions.csv",
        "boundary_condition_id,type,prescribed_temperature,outward_heat_flux,heat_transfer_coefficient,ambient_temperature\n"
        "900,robin,,,10,293.15\n");
    directory.write("elements.csv",
        "element_id,element_type,v0_id,v1_id,v2_id,v3_id,v4_id,v5_id,material_id\n"
        "100,wedge6,10,20,30,40,50,60,700\n");
    directory.write("boundary_faces.csv",
        "boundary_face_id,face_type,v0_id,v1_id,v2_id,v3_id,boundary_condition_id\n"
        "301,triangle3,10,20,30,,900\n302,triangle3,40,50,60,,900\n"
        "303,quadrilateral4,10,20,50,40,900\n"
        "304,quadrilateral4,20,30,60,50,900\n"
        "305,quadrilateral4,30,10,40,60,900\n");

    const heat::InputData data = heat::loadInputDirectory(directory.path());
    check(data.vertexIndex.at(10) == 0 && data.vertexIndex.at(60) == 5,
          "sparse vertex IDs must map to zero-based indices");
    check(data.materialDomainAttribute.at(700) == 1 &&
          data.materialIdByDomainAttribute.at(1) == 700,
          "sparse material ID must not become an MFEM attribute");
    check(data.boundaryConditionBoundaryAttribute.at(900) == 1 &&
          data.boundaryConditionIdByBoundaryAttribute.at(1) == 900,
          "sparse condition ID must not become an MFEM attribute");
    const std::unique_ptr<mfem::Mesh> mesh = heat::buildMfemMesh(data);
    check(mesh->GetAttribute(0) == 1 && mesh->GetBdrAttribute(0) == 1,
          "MFEM must receive contiguous attributes for sparse IDs");
}

void testCsvAndConsistencyFailures()
{
    {
        TestDirectory directory;
        directory.write("vertices.csv", "id,x,y,z\n1,0,0,0\n");
        expectInputError("bad header", [&directory]() {
            heat::loadInputDirectory(directory.path());
        }, {"vertices.csv:1", "<header>"});
    }
    {
        TestDirectory directory;
        directory.write("materials.csv",
            "material_id,thermal_conductivity,density,specific_heat_capacity\n1,10,1000,1000,extra\n");
        expectInputError("extra column", [&directory]() {
            heat::loadInputDirectory(directory.path());
        }, {"materials.csv:2", "<columns>"});
    }
    {
        TestDirectory directory;
        directory.write("vertices.csv",
            "vertex_id,x,y,z\n0,0,0,0\n2,1,0,0\n3,0,1,0\n4,0,0,1\n5,1,0,1\n6,0,1,1\n");
        expectInputError("non-positive ID", [&directory]() {
            heat::loadInputDirectory(directory.path());
        }, {"vertices.csv:2", "vertex_id", "positive external ID"});
    }
    {
        TestDirectory directory;
        directory.write("vertices.csv",
            "vertex_id,x,y,z\n1,0,0,0\n2,0,0,0\n3,0,1,0\n4,0,0,1\n5,1,0,1\n6,0,1,1\n");
        expectInputError("coincident vertices", [&directory]() {
            heat::loadInputDirectory(directory.path());
        }, {"vertices.csv:3", "external ID 2", "coincident"});
    }
    {
        TestDirectory directory;
        directory.write("elements.csv",
            "element_id,element_type,v0_id,v1_id,v2_id,v3_id,v4_id,v5_id,material_id\n"
            "1,brick8,1,2,3,4,5,6,1\n");
        expectInputError("illegal element enum", [&directory]() {
            heat::loadInputDirectory(directory.path());
        }, {"elements.csv:2", "element_type", "external ID 1"});
    }
    {
        TestDirectory directory;
        directory.write("elements.csv",
            "element_id,element_type,v0_id,v1_id,v2_id,v3_id,v4_id,v5_id,material_id\n"
            "1,wedge6,1,2,3,4,5,99,1\n");
        expectInputError("dangling vertex", [&directory]() {
            heat::loadInputDirectory(directory.path());
        }, {"elements.csv:2", "v5_id", "external ID 1", "unknown vertex"});
    }
    {
        TestDirectory directory;
        directory.write("materials.csv",
            "material_id,thermal_conductivity,density,specific_heat_capacity\n1,0,1000,1000\n");
        expectInputError("invalid material", [&directory]() {
            heat::loadInputDirectory(directory.path());
        }, {"materials.csv:2", "thermal_conductivity", "external ID 1"});
    }
    {
        TestDirectory directory;
        directory.write("boundary_conditions.csv",
            "boundary_condition_id,type,prescribed_temperature,outward_heat_flux,heat_transfer_coefficient,ambient_temperature\n"
            "1,dirichlet,300,1,,\n");
        expectInputError("invalid boundary parameters", [&directory]() {
            heat::loadInputDirectory(directory.path());
        }, {"boundary_conditions.csv:2", "outward_heat_flux", "external ID 1"});
    }
    {
        TestDirectory directory;
        directory.write("boundary_faces.csv",
            "boundary_face_id,face_type,v0_id,v1_id,v2_id,v3_id,boundary_condition_id\n"
            "1,triangle3,1,2,3,,1\n2,triangle3,3,2,1,,1\n"
            "3,quadrilateral4,1,2,5,4,1\n4,quadrilateral4,2,3,6,5,1\n"
            "5,quadrilateral4,3,1,4,6,1\n");
        expectInputError("duplicate boundary face", [&directory]() {
            heat::loadInputDirectory(directory.path());
        }, {"boundary_faces.csv:3", "external ID 2", "duplicates"});
    }
    {
        TestDirectory directory;
        directory.write("boundary_faces.csv",
            "boundary_face_id,face_type,v0_id,v1_id,v2_id,v3_id,boundary_condition_id\n"
            "1,triangle3,1,2,4,,1\n2,triangle3,4,5,6,,1\n"
            "3,quadrilateral4,1,2,5,4,1\n4,quadrilateral4,2,3,6,5,1\n"
            "5,quadrilateral4,3,1,4,6,1\n");
        expectInputError("non-element boundary face", [&directory]() {
            heat::loadInputDirectory(directory.path());
        }, {"boundary_faces.csv:2", "external ID 1", "does not match"});
    }
    {
        TestDirectory directory;
        directory.write("boundary_faces.csv",
            "boundary_face_id,face_type,v0_id,v1_id,v2_id,v3_id,boundary_condition_id\n"
            "1,triangle3,1,2,3,,1\n2,triangle3,4,5,6,,1\n"
            "3,quadrilateral4,1,2,5,4,1\n4,quadrilateral4,2,3,6,5,1\n");
        expectInputError("missing exterior face", [&directory]() {
            heat::loadInputDirectory(directory.path());
        }, {"elements.csv:2", "external ID 1", "no boundary_faces.csv record"});
    }
}

void testMfemGeometryFailures()
{
    {
        TestDirectory directory;
        directory.write("vertices.csv",
            "vertex_id,x,y,z\n1,0,0,0\n2,1,0,0\n3,0,1,0\n"
            "4,0,0,1e-14\n5,1,0,1e-14\n6,0,1,1e-14\n");
        const heat::InputData data = heat::loadInputDirectory(directory.path());
        const std::unique_ptr<mfem::Mesh> mesh = heat::buildMfemMesh(data);
        expectInputError("near-degenerate Jacobian", [&data, &mesh]() {
            heat::validateMfemMeshGeometry(*mesh, data);
        }, {"elements.csv:2", "external ID 1", "minimum det(J)", "tolerance"});
    }
    {
        TestDirectory directory;
        directory.write("elements.csv",
            "element_id,element_type,v0_id,v1_id,v2_id,v3_id,v4_id,v5_id,material_id\n"
            "1,wedge6,1,3,2,4,6,5,1\n");
        const heat::InputData data = heat::loadInputDirectory(directory.path());
        expectInputError("reversed wedge orientation", [&data]() {
            ScopedMfemOutputSilencer silenceMfemOutput;
            heat::buildMfemMesh(data);
        }, {"elements.csv", "external IDs 1", "incorrectly oriented"});
    }
}

} // namespace

int main()
{
    try {
        testValidPipeline();
        testEmptyFieldAndZeroAreDistinct();
        testSparseExternalIds();
        testCsvAndConsistencyFailures();
        testMfemGeometryFailures();
    } catch (const std::exception& error) {
        ++failures;
        std::cerr << "UNEXPECTED TEST ERROR: " << error.what() << '\n';
    }

    if (failures != 0) {
        std::cerr << failures << " Step 3 test(s) failed\n";
        return 1;
    }
    std::cout << "All Step 3 tests passed\n";
    return 0;
}
