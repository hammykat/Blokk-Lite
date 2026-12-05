#pragma once
#include "Common.hpp"

#include <unordered_map>

enum class AssetKind { Folder, Image, Audio, Scene, Other };

struct AssetItem {
    std::string name; // file or folder name
    std::string rel;  // path relative to the assets folder, '/' separators
    AssetKind kind;
};

// Lists the assets folder and caches textures for the editor's own rendering (thumbnails, Scene view).
// The engine loads its own copies when entering Play mode.
class AssetRegistry {
public:
    void SetRoot(const fs::path& assetsDir) { m_root = assetsDir; }
    const fs::path& Root() const { return m_root; }

    std::vector<AssetItem> List(const std::string& folderRel) const;
    static AssetKind Classify(const fs::path& p);

    const Texture2D* GetTexture(const std::string& rel) const; // nullptr if missing or unreadable
    void ReloadTextures();                                      // unload cache; textures reload lazily
    void Shutdown() { ReloadTextures(); }                       // must run while the window is still open

private:
    fs::path m_root;
    mutable std::unordered_map<std::string, Texture2D> m_textures;
};
