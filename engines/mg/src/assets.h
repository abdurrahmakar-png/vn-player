// Finds game files under StreamingAssets. Lookups are case-insensitive (the data comes from
// Windows, phone storage is case-sensitive) and directory listings are cached.
#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

namespace mg {

class Assets {
public:
    explicit Assets(std::string root); // StreamingAssets directory, with or without trailing '/'

    const std::string& root() const { return root_; }
    // Real path of `relative` ("CG/Sprite/Re1.png" in any case), or "" if it doesn't exist.
    std::string find(const std::string& relative);
    // Lists files (not directories) in a directory, real names.
    std::vector<std::string> listFiles(const std::string& relativeDir);

    // Image lookup: script name (e.g. "sprite/re1b_def_a1_0") -> real PNG path.
    // Searches the folders of the current artset, trying "<name>_j" first in Japanese.
    std::string findImage(const std::string& name, bool japanese);
    // Audio lookup: folder cascade like "BGM" or "OGBGM:BGM".
    std::string findAudio(const std::string& folders, const std::string& name);

    // Artsets from ModAddArtset; the current one is chosen by the GArtStyle flag.
    struct Artset { std::string name, nameJp, folders; };
    std::vector<Artset> artsets;
    int artset = 0;

    // Names that were looked up but not found (for the error log / tests).
    std::set<std::string> missing;

private:
    struct Dir {
        bool loaded = false;
        std::map<std::string, std::string> entries; // lowercase name -> real name
        std::set<std::string> dirs;                 // lowercase names that are directories
    };
    Dir& dir(const std::string& realPath);
    std::string root_;
    std::map<std::string, Dir> cache_;
    std::map<std::string, std::string> found_; // lookup cache
};

} // namespace mg
