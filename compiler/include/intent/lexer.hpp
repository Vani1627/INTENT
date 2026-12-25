#pragma once

#include "token.hpp"

#include <string>
#include <vector>

namespace intent {

std::vector<Token> tokenize(std::string source);

}
