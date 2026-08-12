#include "heat/input/InputLoader.hpp"
#include "heat/mesh/WedgeTopology.hpp"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

namespace heat {
namespace {

typedef std::vector<std::string> Row;

std::string joinPath(const std::string& directory, const std::string& fileName)
{
    if (!directory.empty() && directory[directory.size() - 1] == '/') {
        return directory + fileName;
    }
    return directory + "/" + fileName;
}

std::string location(const std::string& fileName, std::size_t line,
                     const std::string& field)
{
    std::ostringstream output;
    output << fileName << ':' << line << ": field '" << field << "': ";
    return output.str();
}

void fail(const std::string& fileName, std::size_t line,
          const std::string& field, const std::string& message)
{
    throw InputError(location(fileName, line, field) + message);
}

std::string idLabel(Id id)
{
    std::ostringstream output;
    output << "external ID " << id;
    return output.str();
}

void failForId(const std::string& fileName, std::size_t line,
               const std::string& field, Id id, const std::string& message)
{
    fail(fileName, line, field, idLabel(id) + ": " + message);
}

Row splitCsvLine(std::string line)
{
    if (!line.empty() && line[line.size() - 1] == '\r') {
        line.erase(line.size() - 1);
    }

    Row fields;
    std::size_t begin = 0;
    for (;;) {
        const std::size_t comma = line.find(',', begin);
        if (comma == std::string::npos) {
            fields.push_back(line.substr(begin));
            break;
        }
        fields.push_back(line.substr(begin, comma - begin));
        begin = comma + 1;
    }
    return fields;
}

class FixedCsvFile {
public:
    FixedCsvFile(const std::string& directory, const std::string& fileName,
                 const Row& expectedHeader)
        : fileName_(fileName), input_(joinPath(directory, fileName).c_str()),
          expectedHeader_(expectedHeader), line_(0)
    {
        if (!input_) {
            fail(fileName_, 0, "<file>", "cannot open required file");
        }

        std::string headerLine;
        if (!std::getline(input_, headerLine)) {
            fail(fileName_, 1, "<header>", "missing header");
        }
        line_ = 1;
        const Row header = splitCsvLine(headerLine);
        if (header != expectedHeader_) {
            fail(fileName_, 1, "<header>", "expected '" + render(expectedHeader_) +
                 "', got '" + render(header) + "'");
        }
    }

    bool next(Row& row)
    {
        std::string line;
        if (!std::getline(input_, line)) {
            if (input_.bad()) {
                fail(fileName_, line_ + 1, "<row>", "I/O error while reading");
            }
            return false;
        }
        ++line_;
        row = splitCsvLine(line);
        if (row.size() != expectedHeader_.size()) {
            std::ostringstream message;
            message << "expected " << expectedHeader_.size() << " columns, got "
                    << row.size();
            fail(fileName_, line_, "<columns>", message.str());
        }
        return true;
    }

    const std::string& fileName() const { return fileName_; }
    std::size_t line() const { return line_; }

private:
    static std::string render(const Row& row)
    {
        std::string result;
        for (std::size_t i = 0; i < row.size(); ++i) {
            if (i != 0) {
                result += ',';
            }
            result += row[i];
        }
        return result;
    }

    std::string fileName_;
    std::ifstream input_;
    Row expectedHeader_;
    std::size_t line_;
};

Id parsePositiveId(const std::string& text, const FixedCsvFile& file,
                   const std::string& field)
{
    if (text.empty()) {
        fail(file.fileName(), file.line(), field, "external ID is required");
    }
    if (text[0] == '+' || text[0] == '-' || text[0] == ' ' || text[0] == '\t') {
        fail(file.fileName(), file.line(), field, "expected a positive external ID, got '" + text + "'");
    }

    errno = 0;
    char* end = NULL;
    const long long value = std::strtoll(text.c_str(), &end, 10);
    if (errno == ERANGE || end != text.c_str() + text.size() || value <= 0) {
        fail(file.fileName(), file.line(), field, "expected a positive external ID, got '" + text + "'");
    }
    return static_cast<Id>(value);
}

double parseFiniteDoubleForId(const std::string& text, const FixedCsvFile& file,
                              const std::string& field, Id id)
{
    if (text.empty()) {
        failForId(file.fileName(), file.line(), field, id, "value is required");
    }
    if (text[0] == ' ' || text[0] == '\t') {
        failForId(file.fileName(), file.line(), field, id,
                  "expected a finite floating-point number, got '" + text + "'");
    }

    errno = 0;
    char* end = NULL;
    const double value = std::strtod(text.c_str(), &end);
    if (errno == ERANGE || end != text.c_str() + text.size() || !std::isfinite(value)) {
        failForId(file.fileName(), file.line(), field, id,
                  "expected a finite floating-point number, got '" + text + "'");
    }
    return value;
}

OptionalDouble parseOptionalDoubleForId(const std::string& text,
                                        const FixedCsvFile& file,
                                        const std::string& field, Id id)
{
    if (text.empty()) {
        return OptionalDouble();
    }
    return OptionalDouble(parseFiniteDoubleForId(text, file, field, id));
}

template <typename Map>
void insertUnique(Map& index, Id id, std::size_t position,
                  const FixedCsvFile& file, const std::string& field)
{
    if (!index.insert(std::make_pair(id, position)).second) {
        std::ostringstream message;
        message << "duplicate external ID " << id;
        failForId(file.fileName(), file.line(), field, id, message.str());
    }
}

void requireEmpty(const OptionalDouble& value, const FixedCsvFile& file,
                  const std::string& field, Id id)
{
    if (value.hasValue) {
        failForId(file.fileName(), file.line(), field, id,
             "must be empty for this boundary-condition type");
    }
}

void requirePresent(const OptionalDouble& value, const FixedCsvFile& file,
                    const std::string& field, Id id)
{
    if (!value.hasValue) {
        failForId(file.fileName(), file.line(), field, id,
             "value is required for this boundary-condition type");
    }
}

struct Point {
    double x;
    double y;
    double z;
};

Point subtract(const Point& left, const Point& right)
{
    Point result = {left.x - right.x, left.y - right.y, left.z - right.z};
    return result;
}

Point cross(const Point& left, const Point& right)
{
    Point result = {
        left.y * right.z - left.z * right.y,
        left.z * right.x - left.x * right.z,
        left.x * right.y - left.y * right.x
    };
    return result;
}

double dot(const Point& left, const Point& right)
{
    return left.x * right.x + left.y * right.y + left.z * right.z;
}

double normSquared(const Point& value)
{
    return dot(value, value);
}

double tetrahedronVolumeTimesSix(const Point& p0, const Point& p1,
                                 const Point& p2, const Point& p3)
{
    return dot(cross(subtract(p1, p0), subtract(p2, p0)), subtract(p3, p0));
}

const Vertex& vertexById(const InputData& data, Id id)
{
    return data.vertices[data.vertexIndex.find(id)->second];
}

Point pointForVertex(const Vertex& vertex)
{
    Point point = {vertex.x, vertex.y, vertex.z};
    return point;
}

void checkInitialWedgeGeometry(const WedgeElement& element,
                               const InputData& data)
{
    const Point p0 = pointForVertex(vertexById(data, element.vertexIds[0]));
    const Point p1 = pointForVertex(vertexById(data, element.vertexIds[1]));
    const Point p2 = pointForVertex(vertexById(data, element.vertexIds[2]));
    const Point p3 = pointForVertex(vertexById(data, element.vertexIds[3]));
    const Point p4 = pointForVertex(vertexById(data, element.vertexIds[4]));
    const Point p5 = pointForVertex(vertexById(data, element.vertexIds[5]));

    if (normSquared(cross(subtract(p1, p0), subtract(p2, p0))) == 0.0) {
        failForId("elements.csv", element.sourceLine, "v0_id", element.id,
                  "bottom triangle has zero area");
    }
    if (normSquared(cross(subtract(p4, p3), subtract(p5, p3))) == 0.0) {
        failForId("elements.csv", element.sourceLine, "v3_id", element.id,
                  "top triangle has zero area");
    }

    const double volumeTimesSix =
        std::fabs(tetrahedronVolumeTimesSix(p0, p1, p2, p3)) +
        std::fabs(tetrahedronVolumeTimesSix(p1, p2, p3, p4)) +
        std::fabs(tetrahedronVolumeTimesSix(p2, p3, p4, p5));
    if (volumeTimesSix == 0.0) {
        failForId("elements.csv", element.sourceLine, "element_id", element.id,
                  "wedge has zero volume");
    }
}

struct FaceKey {
    FaceType type;
    std::array<std::size_t, 4> vertexIndices;

    bool operator<(const FaceKey& other) const
    {
        if (type != other.type) {
            return static_cast<int>(type) < static_cast<int>(other.type);
        }
        return vertexIndices < other.vertexIndices;
    }
};

struct ElementFaceReference {
    std::size_t elementIndex;
    WedgeFace wedgeFace;
};

FaceKey makeFaceKey(FaceType type, const std::array<std::size_t, 4>& indices,
                    std::size_t vertexCount)
{
    FaceKey key;
    key.type = type;
    key.vertexIndices = indices;
    std::sort(key.vertexIndices.begin(), key.vertexIndices.begin() + vertexCount);
    for (std::size_t index = vertexCount; index < key.vertexIndices.size(); ++index) {
        key.vertexIndices[index] = 0;
    }
    return key;
}

FaceKey faceKeyForWedgeFace(const WedgeElement& element, WedgeFace wedgeFace,
                            const InputData& data)
{
    const WedgeFaceDefinition& definition =
        mfemWedge6Faces()[static_cast<std::size_t>(wedgeFace)];
    std::array<std::size_t, 4> indices = {{0, 0, 0, 0}};
    for (std::size_t index = 0; index < definition.vertexCount; ++index) {
        const Id vertexId = element.vertexIds[definition.localVertexIndices[index]];
        indices[index] = data.vertexIndex.find(vertexId)->second;
    }
    return makeFaceKey(definition.type, indices, definition.vertexCount);
}

FaceKey faceKeyForBoundaryFace(const BoundaryFace& face, const InputData& data)
{
    const std::size_t vertexCount = face.hasFourthVertex ? 4 : 3;
    std::array<std::size_t, 4> indices = {{0, 0, 0, 0}};
    for (std::size_t index = 0; index < vertexCount; ++index) {
        indices[index] = data.vertexIndex.find(face.vertexIds[index])->second;
    }
    return makeFaceKey(face.type, indices, vertexCount);
}

std::string wedgeFaceVertexIdList(const WedgeElement& element, WedgeFace wedgeFace)
{
    const WedgeFaceDefinition& definition =
        mfemWedge6Faces()[static_cast<std::size_t>(wedgeFace)];
    std::ostringstream output;
    for (std::size_t index = 0; index < definition.vertexCount; ++index) {
        if (index != 0) {
            output << ',';
        }
        output << element.vertexIds[definition.localVertexIndices[index]];
    }
    return output.str();
}

void loadVertices(const std::string& directory, InputData& data)
{
    FixedCsvFile file(directory, "vertices.csv", Row{"vertex_id", "x", "y", "z"});
    Row row;
    while (file.next(row)) {
        Vertex value;
        value.id = parsePositiveId(row[0], file, "vertex_id");
        value.sourceLine = file.line();
        value.x = parseFiniteDoubleForId(row[1], file, "x", value.id);
        value.y = parseFiniteDoubleForId(row[2], file, "y", value.id);
        value.z = parseFiniteDoubleForId(row[3], file, "z", value.id);
        insertUnique(data.vertexIndex, value.id, data.vertices.size(), file, "vertex_id");
        for (std::size_t i = 0; i < data.vertices.size(); ++i) {
            const Vertex& previous = data.vertices[i];
            if (value.x == previous.x && value.y == previous.y && value.z == previous.z) {
                std::ostringstream message;
                message << "coincident with external ID " << previous.id
                        << " (vertices.csv:" << previous.sourceLine << ')';
                failForId(file.fileName(), file.line(), "vertex_id", value.id, message.str());
            }
        }
        data.vertices.push_back(value);
    }
}

void loadMaterials(const std::string& directory, InputData& data)
{
    FixedCsvFile file(directory, "materials.csv",
                      Row{"material_id", "thermal_conductivity", "density",
                          "specific_heat_capacity"});
    Row row;
    while (file.next(row)) {
        Material value;
        value.id = parsePositiveId(row[0], file, "material_id");
        value.sourceLine = file.line();
        value.thermalConductivity = parseFiniteDoubleForId(row[1], file, "thermal_conductivity", value.id);
        value.density = parseFiniteDoubleForId(row[2], file, "density", value.id);
        value.specificHeatCapacity = parseFiniteDoubleForId(row[3], file, "specific_heat_capacity", value.id);
        if (value.thermalConductivity <= 0.0) {
            failForId(file.fileName(), file.line(), "thermal_conductivity", value.id, "must be greater than zero");
        }
        if (value.density <= 0.0) {
            failForId(file.fileName(), file.line(), "density", value.id, "must be greater than zero");
        }
        if (value.specificHeatCapacity <= 0.0) {
            failForId(file.fileName(), file.line(), "specific_heat_capacity", value.id, "must be greater than zero");
        }
        insertUnique(data.materialIndex, value.id, data.materials.size(), file, "material_id");
        data.materials.push_back(value);
    }
}

void loadBoundaryConditions(const std::string& directory, InputData& data)
{
    FixedCsvFile file(directory, "boundary_conditions.csv",
                      Row{"boundary_condition_id", "type", "prescribed_temperature",
                          "outward_heat_flux", "heat_transfer_coefficient", "ambient_temperature"});
    Row row;
    while (file.next(row)) {
        BoundaryCondition value;
        value.id = parsePositiveId(row[0], file, "boundary_condition_id");
        value.sourceLine = file.line();
        value.prescribedTemperature = parseOptionalDoubleForId(row[2], file, "prescribed_temperature", value.id);
        value.outwardHeatFlux = parseOptionalDoubleForId(row[3], file, "outward_heat_flux", value.id);
        value.heatTransferCoefficient = parseOptionalDoubleForId(row[4], file, "heat_transfer_coefficient", value.id);
        value.ambientTemperature = parseOptionalDoubleForId(row[5], file, "ambient_temperature", value.id);

        if (row[1] == "dirichlet") {
            value.type = BoundaryConditionType::Dirichlet;
            requirePresent(value.prescribedTemperature, file, "prescribed_temperature", value.id);
            requireEmpty(value.outwardHeatFlux, file, "outward_heat_flux", value.id);
            requireEmpty(value.heatTransferCoefficient, file, "heat_transfer_coefficient", value.id);
            requireEmpty(value.ambientTemperature, file, "ambient_temperature", value.id);
        } else if (row[1] == "neumann") {
            value.type = BoundaryConditionType::Neumann;
            requireEmpty(value.prescribedTemperature, file, "prescribed_temperature", value.id);
            requirePresent(value.outwardHeatFlux, file, "outward_heat_flux", value.id);
            requireEmpty(value.heatTransferCoefficient, file, "heat_transfer_coefficient", value.id);
            requireEmpty(value.ambientTemperature, file, "ambient_temperature", value.id);
        } else if (row[1] == "robin") {
            value.type = BoundaryConditionType::Robin;
            requireEmpty(value.prescribedTemperature, file, "prescribed_temperature", value.id);
            requireEmpty(value.outwardHeatFlux, file, "outward_heat_flux", value.id);
            requirePresent(value.heatTransferCoefficient, file, "heat_transfer_coefficient", value.id);
            requirePresent(value.ambientTemperature, file, "ambient_temperature", value.id);
            if (value.heatTransferCoefficient.value < 0.0) {
                failForId(file.fileName(), file.line(), "heat_transfer_coefficient", value.id, "must be non-negative");
            }
        } else {
            failForId(file.fileName(), file.line(), "type", value.id,
                 "invalid enum value '" + row[1] +
                 "' (expected dirichlet, neumann, or robin)");
        }

        insertUnique(data.boundaryConditionIndex, value.id,
                     data.boundaryConditions.size(), file, "boundary_condition_id");
        data.boundaryConditions.push_back(value);
    }
}

void loadElements(const std::string& directory, InputData& data)
{
    FixedCsvFile file(directory, "elements.csv",
                      Row{"element_id", "element_type", "v0_id", "v1_id", "v2_id",
                          "v3_id", "v4_id", "v5_id", "material_id"});
    Row row;
    while (file.next(row)) {
        WedgeElement value;
        value.id = parsePositiveId(row[0], file, "element_id");
        value.sourceLine = file.line();
        if (row[1] != "wedge6") {
            failForId(file.fileName(), file.line(), "element_type", value.id,
                 "invalid enum value '" + row[1] + "' (expected wedge6)");
        }
        value.type = ElementType::Wedge6;
        std::set<Id> uniqueVertices;
        for (std::size_t i = 0; i < value.vertexIds.size(); ++i) {
            std::ostringstream field;
            field << 'v' << i << "_id";
            value.vertexIds[i] = parsePositiveId(row[i + 2], file, field.str());
            if (data.vertexIndex.count(value.vertexIds[i]) == 0) {
                failForId(file.fileName(), file.line(), field.str(), value.id,
                          "references unknown vertex external ID " + std::to_string(value.vertexIds[i]));
            }
            if (!uniqueVertices.insert(value.vertexIds[i]).second) {
                failForId(file.fileName(), file.line(), field.str(), value.id,
                          "vertex external IDs must be distinct");
            }
        }
        value.materialId = parsePositiveId(row[8], file, "material_id");
        if (data.materialIndex.count(value.materialId) == 0) {
            failForId(file.fileName(), file.line(), "material_id", value.id,
                      "references unknown material external ID " + std::to_string(value.materialId));
        }
        insertUnique(data.elementIndex, value.id, data.elements.size(), file, "element_id");
        checkInitialWedgeGeometry(value, data);
        data.elements.push_back(value);
    }
}

void loadBoundaryFaces(const std::string& directory, InputData& data)
{
    FixedCsvFile file(directory, "boundary_faces.csv",
                      Row{"boundary_face_id", "face_type", "v0_id", "v1_id", "v2_id",
                          "v3_id", "boundary_condition_id"});
    Row row;
    while (file.next(row)) {
        BoundaryFace value;
        value.id = parsePositiveId(row[0], file, "boundary_face_id");
        value.sourceLine = file.line();
        if (row[1] == "triangle3") {
            value.type = FaceType::Triangle3;
            value.hasFourthVertex = false;
            value.vertexIds[3] = 0;
            if (!row[5].empty()) {
                failForId(file.fileName(), file.line(), "v3_id", value.id,
                          "must be empty for triangle3");
            }
        } else if (row[1] == "quadrilateral4") {
            value.type = FaceType::Quadrilateral4;
            value.hasFourthVertex = true;
        } else {
            failForId(file.fileName(), file.line(), "face_type", value.id,
                 "invalid enum value '" + row[1] +
                 "' (expected triangle3 or quadrilateral4)");
        }

        const std::size_t vertexCount = value.hasFourthVertex ? 4 : 3;
        std::set<Id> uniqueVertices;
        for (std::size_t i = 0; i < vertexCount; ++i) {
            std::ostringstream field;
            field << 'v' << i << "_id";
            value.vertexIds[i] = parsePositiveId(row[i + 2], file, field.str());
            if (data.vertexIndex.count(value.vertexIds[i]) == 0) {
                failForId(file.fileName(), file.line(), field.str(), value.id,
                          "references unknown vertex external ID " + std::to_string(value.vertexIds[i]));
            }
            if (!uniqueVertices.insert(value.vertexIds[i]).second) {
                failForId(file.fileName(), file.line(), field.str(), value.id,
                          "vertex external IDs must be distinct");
            }
        }
        value.boundaryConditionId = parsePositiveId(row[6], file, "boundary_condition_id");
        if (data.boundaryConditionIndex.count(value.boundaryConditionId) == 0) {
            failForId(file.fileName(), file.line(), "boundary_condition_id", value.id,
                      "references unknown boundary-condition external ID " +
                      std::to_string(value.boundaryConditionId));
        }
        insertUnique(data.boundaryFaceIndex, value.id, data.boundaryFaces.size(),
                     file, "boundary_face_id");
        data.boundaryFaces.push_back(value);
    }
}

void matchBoundaryFaces(InputData& data)
{
    typedef std::vector<ElementFaceReference> ElementFaceReferences;
    std::map<FaceKey, ElementFaceReferences> elementFaces;

    for (std::size_t elementIndex = 0; elementIndex < data.elements.size(); ++elementIndex) {
        const WedgeElement& element = data.elements[elementIndex];
        for (std::size_t faceIndex = 0; faceIndex < mfemWedge6Faces().size(); ++faceIndex) {
            const WedgeFace wedgeFace = static_cast<WedgeFace>(faceIndex);
            const FaceKey key = faceKeyForWedgeFace(element, wedgeFace, data);
            ElementFaceReferences& references = elementFaces[key];
            references.push_back(ElementFaceReference{elementIndex, wedgeFace});
            if (references.size() > 2) {
                std::ostringstream message;
                message << "non-manifold face " << wedgeFaceVertexIdList(element, wedgeFace)
                        << " is shared by more than two elements";
                failForId("elements.csv", element.sourceLine, "element_id", element.id,
                          message.str());
            }
        }
    }

    std::map<FaceKey, std::size_t> boundaryRecordByFace;
    for (std::size_t boundaryIndex = 0; boundaryIndex < data.boundaryFaces.size(); ++boundaryIndex) {
        BoundaryFace& boundaryFace = data.boundaryFaces[boundaryIndex];
        const FaceKey key = faceKeyForBoundaryFace(boundaryFace, data);
        const std::pair<std::map<FaceKey, std::size_t>::iterator, bool> inserted =
            boundaryRecordByFace.insert(std::make_pair(key, boundaryIndex));
        if (!inserted.second) {
            const BoundaryFace& previous = data.boundaryFaces[inserted.first->second];
            std::ostringstream message;
            message << "duplicates boundary face external ID " << previous.id
                    << " (boundary_faces.csv:" << previous.sourceLine << ')';
            failForId("boundary_faces.csv", boundaryFace.sourceLine, "face_type",
                      boundaryFace.id, message.str());
        }

        const std::map<FaceKey, ElementFaceReferences>::const_iterator found =
            elementFaces.find(key);
        if (found == elementFaces.end()) {
            failForId("boundary_faces.csv", boundaryFace.sourceLine, "face_type",
                      boundaryFace.id, "does not match a face of any wedge6 element");
        }
        if (found->second.size() != 1) {
            const WedgeElement& owner = data.elements[found->second[0].elementIndex];
            std::ostringstream message;
            message << "matches an internal face shared by " << found->second.size()
                    << " elements (including external ID " << owner.id << ')';
            failForId("boundary_faces.csv", boundaryFace.sourceLine, "face_type",
                      boundaryFace.id, message.str());
        }

        const ElementFaceReference& reference = found->second[0];
        const WedgeElement& owner = data.elements[reference.elementIndex];
        const WedgeFaceDefinition& definition =
            mfemWedge6Faces()[static_cast<std::size_t>(reference.wedgeFace)];
        boundaryFace.owningElementIndex = reference.elementIndex;
        boundaryFace.owningWedgeFaceIndex = static_cast<std::size_t>(reference.wedgeFace);
        boundaryFace.mfemOrientedVertexIndices = {{0, 0, 0, 0}};
        for (std::size_t index = 0; index < definition.vertexCount; ++index) {
            const Id vertexId = owner.vertexIds[definition.localVertexIndices[index]];
            boundaryFace.mfemOrientedVertexIndices[index] =
                data.vertexIndex.find(vertexId)->second;
        }
    }

    for (std::map<FaceKey, ElementFaceReferences>::const_iterator it = elementFaces.begin();
         it != elementFaces.end(); ++it) {
        if (it->second.size() != 1 || boundaryRecordByFace.count(it->first) != 0) {
            continue;
        }
        const ElementFaceReference& reference = it->second[0];
        const WedgeElement& owner = data.elements[reference.elementIndex];
        std::ostringstream message;
        message << "exterior face " << wedgeFaceVertexIdList(owner, reference.wedgeFace)
                << " has no boundary_faces.csv record";
        failForId("elements.csv", owner.sourceLine, "element_id", owner.id, message.str());
    }
}

void buildMfemIdMappings(InputData& data)
{
    data.materialDomainAttribute.clear();
    data.boundaryConditionBoundaryAttribute.clear();
    data.materialIdByDomainAttribute.clear();
    data.boundaryConditionIdByBoundaryAttribute.clear();

    // Attribute zero is reserved by MFEM and deliberately has no external ID.
    data.materialIdByDomainAttribute.push_back(0);
    for (std::size_t index = 0; index < data.materials.size(); ++index) {
        const int attribute = static_cast<int>(index + 1);
        const Id id = data.materials[index].id;
        data.materialDomainAttribute.insert(std::make_pair(id, attribute));
        data.materialIdByDomainAttribute.push_back(id);
    }

    data.boundaryConditionIdByBoundaryAttribute.push_back(0);
    for (std::size_t index = 0; index < data.boundaryConditions.size(); ++index) {
        const int attribute = static_cast<int>(index + 1);
        const Id id = data.boundaryConditions[index].id;
        data.boundaryConditionBoundaryAttribute.insert(std::make_pair(id, attribute));
        data.boundaryConditionIdByBoundaryAttribute.push_back(id);
    }
}

} // namespace

InputData loadInputDirectory(const std::string& directory)
{
    InputData data;
    loadVertices(directory, data);
    loadMaterials(directory, data);
    loadBoundaryConditions(directory, data);
    loadElements(directory, data);
    loadBoundaryFaces(directory, data);
    matchBoundaryFaces(data);
    buildMfemIdMappings(data);
    return data;
}

} // namespace heat
