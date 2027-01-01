# TypeMigrator

> Editor-only **Unreal Engine 5.8+** plugin for migrating Blueprint `UserDefinedStruct` / `UserDefinedEnum` assets to native C++, dumping Blueprints to AI-ready **Schema v2 JSON**, rebuilding Tier 1 Blueprints, and exporting Tier 1 C++ class scaffolds.

[![UE 5.8+](https://img.shields.io/badge/Unreal%20Engine-5.8%2B-black.svg?logo=unrealengine)](https://www.unrealengine.com)
[![Tests](https://img.shields.io/badge/Tests-5%2F5%20Passing-brightgreen.svg)](docs/USER_GUIDE.md#verified-automation-tests)
[![License: MIT](https://img.shields.io/badge/License-MIT-gold.svg)](LICENSE)
[![Editor Only](https://img.shields.io/badge/Module-Editor--Only-zinc.svg)](docs/ARCHITECTURE.md)

![TypeMigrator Banner](Resources/social-preview.png)

## Highlights
- **Struct/Enum → C++**: Topological export with GUID-stripped fields, primitive defaults, and safe `operator==` / `HashCombine`.
- **AI-Ready JSON v2 Dumper**: Captures `CDOOverrides`, full `CDODefaults`, SCS components, `K2Node` metadata, and `PinSubCategory`.
- **Tier 1 Round-Trip & C++ Scaffold**: Rebuild Blueprints from JSON (`-mode=rebuild`) or export `.h`/`.cpp` stubs (`-mode=tocpp`).
- **Pre-Compiled Win64**: Drop-in `.dll` + `.modules` included (Editor-only; never shipped in runtime builds).

## How It Works

```mermaid
flowchart LR
    Assets["BP Structs / Enums / Blueprints"] --> Mode{"Commandlet Mode"}
    Mode -->|export / remap| Hdr["HeaderGenerator -> Native C++ + ReferenceRemapper"]
    Mode -->|dump| Json["BlueprintDumper -> Schema v2 JSON (CDO / SCS / K2Node)"]
    Json --> Rebuild["-mode=rebuild -> Tier 1 Blueprint"]
    Json --> ToCpp["-mode=tocpp -> Tier 1 C++ Scaffold"]
```

## Quick Install
1. Download `TypeMigrator-UE5.8-v1.0.0.zip` from [Releases](https://github.com/1SHAMAY1/Plugin-TypeMigrator/releases/tag/v1.0.0) (or clone into `Plugins/TypeMigrator/`).
2. Enable **TypeMigrator** under **Edit > Plugins > Editor**.

## Documentation
| Guide | Description |
| :--- | :--- |
| [docs/USER_GUIDE.md](docs/USER_GUIDE.md) | Editor toolbar actions, CLI modes, and headless test command |
| [docs/API_REFERENCE.md](docs/API_REFERENCE.md) | Full C++ & Blueprint API reference (signatures, access & purpose) |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | Module design, Schema v2 JSON format, and safety guarantees |
| [CHANGELOG.md](CHANGELOG.md) | Version history and release notes |
| [CONTRIBUTING.md](CONTRIBUTING.md) | How to contribute, code style, and PR checklist |
| [SECURITY.md](SECURITY.md) | Private vulnerability reporting |

---
Part of the [**Unreal Essential Suite**](https://github.com/1SHAMAY1/Unreal-Essential-Suite) · [MIT License](LICENSE) · [Shankharaj Datta](https://www.linkedin.com/in/shankharaj-datta-45921a28a/)
