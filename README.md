# pk-tools

LEGO Universe PK archive tools. CLI extractor and Qt6 GUI viewer.

> **Note:** This project was developed with significant AI assistance (Claude by Anthropic). All code has been reviewed and validated by the project maintainer, but AI-generated code may contain subtle issues. Contributions and reviews are welcome.

Part of the [LU-Rebuilt](https://github.com/LU-Rebuilt) project.

## Tools

### pk_extractor

Extract all files from a PK archive to disk.

```
pk_extractor <file.pk> [output_dir]
```

Extracts each entry as `entry_N.bin`. Automatically decompresses SD0-compressed entries. Prints entry metadata (CRC, sizes, compression flag) to stdout.

### pk_unpack

Unpack a whole packed client into its folders, with the names from its manifest.

```
pk_unpack <client_dir> <output_dir> [manifest]
```

The client folder is only read. Without a manifest, `versions/trunk.txt` is looked for in and beside the client. Files whose name the manifest does not have go to `_unknown/`.

### pk_viewer

![All packs of a packed client, with the names of their files](docs/images/pk-viewer.png)

Qt6 GUI for browsing and extracting PK archives. Requires Qt6.

```
pk_viewer [file.pk]
```

**Features:**
- Open a single .pk file or set a client root to auto-load all .pk archives with multithreaded parallel loading
- Filename resolution using the `versions/trunk.txt` manifest (by pack key, then MD5 and size, so paths that share a key are told apart)
- File type detection from resolved filename extensions and magic bytes
- Search/filter box for finding files by name or type across all loaded packs
- Extract individual files, multiple selected files, or all files preserving directory structure
- Double-click to detect a file's type from its content
- Multi-pack tree view with expandable pack nodes

**Keyboard shortcuts:**
- `Ctrl+O` — Open single archive
- `Ctrl+R` — Set client root (loads all packs + manifest)
- `Ctrl+E` — Extract selected entries
- `Ctrl+Shift+E` — Extract all entries

**Setup:** Set the client root to the game's install directory (the folder containing `versions/` and `client/`). The viewer loads `versions/trunk.txt` for the file names.

## Building

```bash
cmake -B build
cmake --build build -j$(nproc)
```

pk_viewer is skipped automatically if Qt6 is not found.

For local development:

```bash
cmake -B build -DFETCHCONTENT_SOURCE_DIR_LU_ASSETS=/path/to/local/lu-assets \
               -DFETCHCONTENT_SOURCE_DIR_TOOL_COMMON=/path/to/local/tool-common
```

## Acknowledgments

Format parsers built from:
- **[lcdr/lu_formats](https://github.com/lcdr/lu_formats)** — Kaitai Struct PK/SD0 format definitions
- **[lcdr/utils](https://github.com/lcdr/utils)** — Python PK/SD0 reference implementations
- **[DarkflameServer](https://github.com/DarkflameServer/DarkflameServer)** — PackRecord structure reference
- **Ghidra reverse engineering** of the original LEGO Universe client binary

## License and credit

Copyright (C) 2026 [the LU-Rebuilt contributors](https://github.com/LU-Rebuilt). Free software under the [GNU Affero General Public License, version 3](LICENSE): use it, change it and pass it on, but keep the copyright line and the license, say what you changed, and offer the source code, also to people who only use it over a network. What you make with it is yours; the license is about the program, not about your mods.

You do not have to name us anywhere else. If you would like to:

> Made with [LU PK Tools](https://github.com/LU-Rebuilt/pk-tools) by the LU-Rebuilt contributors

The libraries in it have licenses of their own: [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES).

LEGO and LEGO Universe are trademarks of the LEGO Group. This project is not affiliated with or endorsed by the LEGO Group, NetDevil or Gazillion Entertainment. The game's own files are not covered by this license.
