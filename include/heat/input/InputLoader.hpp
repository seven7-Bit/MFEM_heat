#ifndef HEAT_INPUT_INPUT_LOADER_HPP
#define HEAT_INPUT_INPUT_LOADER_HPP

#include "heat/input/InputData.hpp"

#include <stdexcept>
#include <string>

namespace heat {

class InputError : public std::runtime_error {
public:
    explicit InputError(const std::string& message) : std::runtime_error(message) {}
};

// Loads exactly the five CSV files defined by docs/input_format.md.
InputData loadInputDirectory(const std::string& directory);

} // namespace heat

#endif
