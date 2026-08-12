#include "heat/mesh/MfemGeometryValidator.hpp"

#include "heat/input/InputLoader.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>
#include <string>

namespace heat {
namespace {

InputError geometryError(const WedgeElement& element, const std::string& field,
                         const std::string& reason)
{
    std::ostringstream output;
    output << "elements.csv:" << element.sourceLine << ": field '" << field
           << "': external ID " << element.id << ": " << reason;
    return InputError(output.str());
}

double characteristicLength(const WedgeElement& element, const InputData& data)
{
    long double maximumDistanceSquared = 0.0L;
    for (std::size_t first = 0; first < element.vertexIds.size(); ++first) {
        const Vertex& firstVertex =
            data.vertices[data.vertexIndex.find(element.vertexIds[first])->second];
        for (std::size_t second = first + 1; second < element.vertexIds.size();
             ++second) {
            const Vertex& secondVertex =
                data.vertices[data.vertexIndex.find(element.vertexIds[second])->second];
            const long double dx = static_cast<long double>(firstVertex.x) - secondVertex.x;
            const long double dy = static_cast<long double>(firstVertex.y) - secondVertex.y;
            const long double dz = static_cast<long double>(firstVertex.z) - secondVertex.z;
            const long double distanceSquared = dx * dx + dy * dy + dz * dz;
            maximumDistanceSquared = std::max(maximumDistanceSquared, distanceSquared);
        }
    }

    const long double length = std::sqrt(maximumDistanceSquared);
    const double result = static_cast<double>(length);
    if (!std::isfinite(result) || result <= 0.0) {
        throw geometryError(element, "element_id",
                            "cannot determine a finite positive element scale");
    }
    return result;
}

double scaledCubicTolerance(const WedgeElement& element, double length,
                            double relativeTolerance,
                            const std::string& toleranceName)
{
    const long double scaled = static_cast<long double>(relativeTolerance) *
                               length * length * length;
    const double result = static_cast<double>(scaled);
    if (!std::isfinite(result) || result <= 0.0) {
        throw geometryError(element, "element_id",
                            "invalid scale-adjusted " + toleranceName);
    }
    return result;
}

} // namespace

GeometryValidationOptions::GeometryValidationOptions()
    : wedgeIntegrationOrder(4),
      relativeJacobianTolerance(1.0e-12),
      relativeVolumeTolerance(1.0e-12)
{
}

std::vector<ElementGeometryReport> validateMfemMeshGeometry(
    mfem::Mesh& mesh, const InputData& data,
    const GeometryValidationOptions& options)
{
    if (mesh.GetNE() != static_cast<int>(data.elements.size())) {
        throw InputError("MFEM mesh element count does not match InputData");
    }
    if (options.wedgeIntegrationOrder < 1 ||
        !std::isfinite(options.relativeJacobianTolerance) ||
        !std::isfinite(options.relativeVolumeTolerance) ||
        options.relativeJacobianTolerance <= 0.0 ||
        options.relativeVolumeTolerance <= 0.0) {
        throw InputError("invalid centralized geometry-validation options");
    }

    std::vector<ElementGeometryReport> reports;
    reports.reserve(data.elements.size());

    for (std::size_t elementIndex = 0; elementIndex < data.elements.size();
         ++elementIndex) {
        const WedgeElement& element = data.elements[elementIndex];
        mfem::ElementTransformation* transformation =
            mesh.GetElementTransformation(static_cast<int>(elementIndex));
        if (transformation == NULL) {
            throw geometryError(element, "element_id",
                                "MFEM returned a null element transformation");
        }
        if (transformation->GetGeometryType() != mfem::Geometry::PRISM) {
            throw geometryError(element, "element_type",
                                "MFEM element geometry is not a prism");
        }

        const double length = characteristicLength(element, data);
        const double jacobianTolerance = scaledCubicTolerance(
            element, length, options.relativeJacobianTolerance,
            "Jacobian tolerance");
        const double volumeTolerance = scaledCubicTolerance(
            element, length, options.relativeVolumeTolerance,
            "volume tolerance");

        const int integrationOrder = std::max(
            options.wedgeIntegrationOrder, 2 * transformation->OrderJ());
        const mfem::IntegrationRule& integrationRule =
            mfem::IntRules.Get(mfem::Geometry::PRISM, integrationOrder);
        double minimumDeterminant = std::numeric_limits<double>::infinity();

        for (int pointIndex = 0; pointIndex < integrationRule.GetNPoints();
             ++pointIndex) {
            const mfem::IntegrationPoint& point =
                integrationRule.IntPoint(pointIndex);
            transformation->SetIntPoint(&point);
            const double determinant = transformation->Jacobian().Det();
            if (!std::isfinite(determinant)) {
                std::ostringstream reason;
                reason << "Jacobian determinant is NaN/Inf at prism integration point "
                       << pointIndex;
                throw geometryError(element, "element_id", reason.str());
            }
            minimumDeterminant = std::min(minimumDeterminant, determinant);
        }

        if (minimumDeterminant < -jacobianTolerance) {
            std::ostringstream reason;
            reason << "reversed or twisted wedge: minimum det(J)="
                   << minimumDeterminant << " < -tolerance="
                   << -jacobianTolerance;
            throw geometryError(element, "element_id", reason.str());
        }
        if (minimumDeterminant <= jacobianTolerance) {
            std::ostringstream reason;
            reason << "degenerate or nearly degenerate wedge: minimum det(J)="
                   << minimumDeterminant << " <= tolerance="
                   << jacobianTolerance;
            throw geometryError(element, "element_id", reason.str());
        }

        const double volume = mesh.GetElementVolume(static_cast<int>(elementIndex));
        if (!std::isfinite(volume)) {
            throw geometryError(element, "element_id",
                                "MFEM element volume is NaN/Inf");
        }
        if (volume <= volumeTolerance) {
            std::ostringstream reason;
            reason << "degenerate or nearly degenerate wedge: volume=" << volume
                   << " <= tolerance=" << volumeTolerance;
            throw geometryError(element, "element_id", reason.str());
        }

        ElementGeometryReport report;
        report.elementId = element.id;
        report.characteristicLength = length;
        report.minimumJacobianDeterminant = minimumDeterminant;
        report.volume = volume;
        report.jacobianTolerance = jacobianTolerance;
        report.volumeTolerance = volumeTolerance;
        reports.push_back(report);
    }

    return reports;
}

} // namespace heat
