#pragma once

#include "ast.hpp"

#include <filesystem>
#include <memory>
#include <vector>

namespace intent {

void executeProgram(std::vector<std::unique_ptr<Stmt>>& program,
                    std::filesystem::path sourcePath);

}
