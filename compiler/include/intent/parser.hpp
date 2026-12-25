#pragma once

#include "ast.hpp"
#include "token.hpp"

#include <memory>
#include <vector>

namespace intent {

std::vector<std::unique_ptr<Stmt>> parseProgram(std::vector<Token> tokens);

}
