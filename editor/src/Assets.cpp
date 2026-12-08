#include "Assets.hpp"

#include <cctype>

AssetKind AssetRegistry::Classify(const fs::path& p) {
    std::error_code ec;
    if (fs::is_directory(p, ec)) return AssetKind::Folder;
    std::string ext = p.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    for (const char* e : { ".png", ".jpg", ".jpeg", ".bmp", ".tga", ".gif", ".qoi" })
        if (ext == e) return AssetKind::Image;
    for (const char* e : { ".wav", ".mp3", ".ogg", ".flac" })
        if (ext == e) return AssetKind::Audio;
    if (ext == ".blokkscene") return AssetKind::Scene;
    return AssetKind::Other;
}

std::vector<AssetItem> AssetRegistry::List(const std::string& folderRel) const {
    std::vector<AssetItem> items;
    std::error_code ec;
    const fs::path dir = folderRel.empty() ? m_root : m_root / PathFromUtf8(folderRel);
    if (!fs::is_directory(dir, ec)) return items;

    for (const fs::directory_entry& entry : fs::directory_iterator(dir, ec)) {
        const fs::path& p = entry.path();
        const std::string name = PathUtf8(p.filename());
        if (name.empty() || name[0] == '.') continue;
        if (p.extension() == ".blokkproject") continue;
        AssetItem item;
        item.name = name;
        item.rel = folderRel.empty() ? name : folderRel + "/" + name;
        item.kind = Classify(p);
        items.push_back(std::move(item));
    }
    std::sort(items.begin(), items.end(), [](const AssetItem& a, const AssetItem& b) {
        const bool fa = a.kind == AssetKind::Folder, fb = b.kind == AssetKind::Folder;
        if (fa != fb) return fa;
        return std::lexicographical_compare(a.name.begin(), a.name.end(), b.name.begin(), b.name.end(),
            [](char x, char y) { return std::tolower(static_cast<unsigned char>(x)) < std::tolower(static_cast<unsigned char>(y)); });
    });
    return items;
}

const Texture2D* AssetRegistry::GetTexture(const std::string& rel) const {
    if (rel.empty()) return nullptr;
    auto it = m_textures.find(rel);
    if (it == m_textures.end()) {
        Texture2D tex{};
        std::error_code ec;
        const fs::path full = m_root / PathFromUtf8(rel);
        if (fs::exists(full, ec)) {
            tex = LoadTexture(PathUtf8(full).c_str());
            if (tex.id != 0) SetTextureFilter(tex, TEXTURE_FILTER_POINT);
        }
        it = m_textures.emplace(rel, tex).first; // failures are cached as id 0 until the next reload
    }
    return it->second.id != 0 ? &it->second : nullptr;
}

void AssetRegistry::ReloadTextures() {
    for (auto& [rel, tex] : m_textures)
        if (tex.id != 0) UnloadTexture(tex);
    m_textures.clear();
}
