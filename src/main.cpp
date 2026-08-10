#include "heat/input/InputLoader.hpp"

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
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Input error: " << error.what() << '\n';
        return 1;
    }
}
