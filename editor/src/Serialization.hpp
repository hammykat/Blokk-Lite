#pragma once
#include "Scene.hpp"

namespace Serialization {
bool SaveScene(const Scene& scene, const fs::path& path, std::string& err);
bool LoadScene(Scene& out, const fs::path& path, std::string& err);
bool SaveProject(const Project& project, std::string& err);
bool LoadProject(Project& out, const fs::path& file, std::string& err);
} // namespace Serialization
