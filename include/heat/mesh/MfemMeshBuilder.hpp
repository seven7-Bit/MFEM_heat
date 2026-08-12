#ifndef HEAT_MESH_MFEM_MESH_BUILDER_HPP
#define HEAT_MESH_MFEM_MESH_BUILDER_HPP

#include "heat/input/InputData.hpp"

#include <mfem/mesh/mesh.hpp>

#include <memory>

namespace heat {

// Constructs and finalizes a linear 3D MFEM wedge mesh. No orientation is
// repaired: invalid volume or boundary orientation causes InputError.
std::unique_ptr<mfem::Mesh> buildMfemMesh(const InputData& data);

} // namespace heat

#endif
