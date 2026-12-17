// pk_unpack — Extract a packed LEGO Universe client to a directory tree.
//
// Usage:
//   pk_unpack <client_dir> <output_dir> [manifest]
//
// <client_dir>  Root of the packed client (must contain res/pack/, or client/res/pack/).
// <output_dir>  Destination directory (created if needed). Files are written
//               preserving their original relative paths.
// [manifest]    Optional path to a manifest file (trunk.txt / hotfix.txt).
//               If omitted, versions/trunk.txt (then hotfix.txt) is looked for beside
//               and inside the client folder.
//
// Packs index files by a key computed from the path (lu-assets pack_catalog.h; the
// client's PackCatalog::ComputePackCatalogKey). The manifest supplies the paths. Each
// pack's own records are walked, and a record is named by the manifest entry whose key,
// MD5 and size match it. That matters when two paths share a key: LU's manifests have
// three such pairs, and a pack record holds only one of the two files.
//
// When the same path turns up in several packs, the copy whose MD5 matches the manifest
// wins, then the copy in the pack primary.pki names (the one the client reads).
//
// Records no manifest path explains (e.g. audio assets) are still extracted, as
// _unknown/crc_<hex>.bin. A record whose key several paths share but whose bytes match
// none of them goes to _collisions/<hex>/<md5>.bin.

#include "netdevil/archive/manifest/manifest.h"
#include "netdevil/archive/pk/pk_reader.h"
#include "netdevil/archive/pki/pki_reader.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;

static void print_help() {
    std::fprintf(stderr,
        "pk_unpack — Extract a packed LEGO Universe client\n\n"
        "Usage: pk_unpack <client_dir> <output_dir> [manifest]\n"
        "\n"
        "  client_dir   Root of the packed client (contains res/pack/)\n"
        "  output_dir   Output directory (created if needed)\n"
        "  manifest     Optional manifest file (trunk.txt / hotfix.txt).\n"
        "               Auto-detected from versions/ if not given.\n"
        "\n"
        "Without a manifest, files are extracted as _unknown/crc_<hex>.bin.\n"
        "Files matching the manifest are extracted with their original paths.\n");
}

static std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
        [](unsigned char c) { return c == '\\' ? '/' : static_cast<char>(std::tolower(c)); });
    return s;
}

// Output path for a manifest path: lowercase, forward slashes, without "client/res/".
static std::string output_rel(const std::string& manifest_path) {
    std::string p = lower(manifest_path);
    if (p.rfind("client/res/", 0) == 0) return p.substr(11);
    if (p.rfind("client/", 0) == 0) return p.substr(7);
    return p;
}

static std::optional<std::vector<uint8_t>> read_all(const fs::path& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return std::nullopt;
    auto sz = in.tellg();
    in.seekg(0);
    std::vector<uint8_t> data(static_cast<size_t>(sz));
    in.read(reinterpret_cast<char*>(data.data()), sz);
    return data;
}

static bool write_file(const fs::path& path, const std::vector<uint8_t>& data) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    return out.good();
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        print_help();
        return 1;
    }

    std::string arg1 = argv[1];
    if (arg1 == "-h" || arg1 == "--help") { print_help(); return 0; }

    fs::path client_dir(argv[1]);
    fs::path output_dir(argv[2]);
    fs::path manifest_path = argc >= 4 ? fs::path(argv[3]) : fs::path{};
    fs::path install_dir = client_dir;

    // Validate: must have res/pack/
    fs::path pack_dir = client_dir / "res" / "pack";
    if (!fs::exists(pack_dir)) {
        pack_dir = client_dir / "client" / "res" / "pack";
        if (!fs::exists(pack_dir)) {
            std::fprintf(stderr, "Error: no res/pack/ directory found in '%s'\n",
                client_dir.string().c_str());
            return 1;
        }
        client_dir = client_dir / "client";
    } else {
        install_dir = client_dir.parent_path();
    }
    std::vector<fs::path> version_dirs = {client_dir / "versions", install_dir / "versions"};

    if (manifest_path.empty()) {
        for (const auto& dir : version_dirs) {
            for (const char* name : {"trunk.txt", "hotfix.txt"}) {
                if (manifest_path.empty() && fs::exists(dir / name)) manifest_path = dir / name;
            }
        }
    }

    std::unique_ptr<lu::assets::PackManifestIndex> manifest;
    if (!manifest_path.empty() && fs::exists(manifest_path)) {
        auto raw = read_all(manifest_path);
        std::string text(raw ? reinterpret_cast<const char*>(raw->data()) : "", raw ? raw->size() : 0);
        manifest = std::make_unique<lu::assets::PackManifestIndex>(lu::assets::manifest_parse(text));
        std::fprintf(stderr, "Manifest: %s (%zu file entries)\n",
            manifest_path.string().c_str(), manifest->size());
    } else {
        std::fprintf(stderr, "No manifest found: files will be named by CRC\n");
    }

    // primary.pki: the pack the client reads each key from.
    std::unordered_map<uint32_t, std::string> catalog_pack;
    for (const auto& dir : version_dirs) {
        if (!catalog_pack.empty() || !fs::exists(dir / "primary.pki")) continue;
        try {
            auto raw = read_all(dir / "primary.pki");
            if (!raw) continue;
            auto pki = lu::assets::pki_parse(*raw);
            for (const auto& e : pki.entries) {
                if (e.pack_index < pki.pack_paths.size())
                    catalog_pack[e.crc] = lower(fs::path(pki.pack_path_normalized(e.pack_index)).filename().string());
            }
            std::fprintf(stderr, "Catalog: %s (%zu keys)\n", (dir / "primary.pki").string().c_str(), catalog_pack.size());
        } catch (const std::exception& e) {
            std::fprintf(stderr, "Catalog: cannot read %s: %s\n", (dir / "primary.pki").string().c_str(), e.what());
        }
    }

    std::vector<fs::path> pk_files;
    for (auto& e : fs::directory_iterator(pack_dir)) {
        if (e.is_regular_file() && e.path().extension() == ".pk")
            pk_files.push_back(e.path());
    }
    std::sort(pk_files.begin(), pk_files.end());

    if (pk_files.empty()) {
        std::fprintf(stderr, "Error: no .pk files in %s\n", pack_dir.string().c_str());
        return 1;
    }
    std::fprintf(stderr, "Found %zu .pk archives\n", pk_files.size());

    // Output path → rank of the copy written there: 2 MD5 matches the manifest,
    // 1 from the catalog's pack, 0 any other copy.
    std::unordered_map<std::string, int> written;
    size_t extracted = 0, named = 0, verified_count = 0, unnamed = 0, collisions = 0,
           duplicates = 0, failed = 0;

    for (auto& pk_path : pk_files) {
        auto pk_data = read_all(pk_path);
        if (!pk_data) { std::fprintf(stderr, "  skip: cannot open %s\n", pk_path.filename().string().c_str()); continue; }
        std::string pack_name = lower(pk_path.filename().string());

        std::unique_ptr<lu::assets::PkArchive> archive;
        try {
            archive = std::make_unique<lu::assets::PkArchive>(*pk_data);
        } catch (const std::exception& e) {
            std::fprintf(stderr, "  skip: %s: %s\n", pk_path.filename().string().c_str(), e.what());
            continue;
        }
        const lu::assets::PkArchive& pk = *archive;
        std::fprintf(stderr, "  %s: %zu entries\n", pk_path.filename().string().c_str(), pk.entry_count());

        pk.for_each([&](size_t, const lu::assets::PackIndexEntry& entry) {
            char hex[16];
            std::snprintf(hex, sizeof(hex), "%08x", entry.crc);
            std::string rel;
            int rank = 0;
            bool verified = false;
            const lu::assets::ManifestFile* m = manifest ? manifest->resolve(entry, &verified) : nullptr;
            if (m) {
                rel = output_rel(m->path);
                auto c = catalog_pack.find(entry.crc);
                rank = verified ? 2 : (c != catalog_pack.end() && c->second == pack_name ? 1 : 0);
            } else if (manifest && !manifest->candidates(entry.crc).empty()) {
                std::string md5(entry.uncompressed_hash, strnlen(entry.uncompressed_hash, 32));
                rel = std::string("_collisions/") + hex + "/" + lower(md5) + ".bin";
                ++collisions;
            } else {
                rel = std::string("_unknown/crc_") + hex + ".bin";
            }

            auto prev = written.find(rel);
            if (prev != written.end() && prev->second >= rank) { ++duplicates; return; }

            try {
                auto data = pk.extract(entry);
                if (!write_file(output_dir / rel, data)) {
                    std::fprintf(stderr, "    write failed: %s\n", (output_dir / rel).string().c_str());
                    ++failed;
                    return;
                }
                if (prev == written.end()) {
                    ++extracted;
                    if (m) { ++named; if (verified) ++verified_count; }
                    else if (rel.rfind("_unknown/", 0) == 0) ++unnamed;
                }
                written[rel] = rank;
            } catch (const std::exception& e) {
                std::fprintf(stderr, "    extract error crc=%s: %s\n", hex, e.what());
                ++failed;
            }
        });
    }

    std::fprintf(stderr,
        "\nDone: %zu files (%zu named, %zu of them MD5-verified; %zu unnamed; %zu unresolved key collisions),\n"
        "      %zu duplicate records skipped, %zu failed\n"
        "Output: %s\n",
        extracted, named, verified_count, unnamed, collisions, duplicates, failed,
        output_dir.string().c_str());

    return failed > 0 ? 1 : 0;
}
