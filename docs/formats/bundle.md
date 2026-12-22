# The bundle file

What a product bundles from its `examples/` folder, and how the bundled
presets are shown. One file per product, `examples/bundle.yaml` in its
part of the source repository. Every distribution that bundles examples
(the Qt6, Swift and Web frontends) is built from it, and bundles exactly
what it lists: nothing else from `examples/` comes along. The examples
folder as a whole is not a release file; the documentation explains how
to get every example from the source repository.

The bundle is a selection. Examples that are not listed stay in the
source repository only.

## 1. Keys

| Key | Required | Meaning |
|---|---|---|
| `format` | yes | `example-bundle` |
| `format-version` | yes | `1` |
| `startup` | yes | The startup presets, one entry each (§2), in the order in which they are offered; `[]` for a product without one |
| `groups` | yes | The groups of examples, in the order in which they are shown; each has `group` (its name, as shown), `examples` (its entries, §2, in the order in which they are shown) and, where they are for one family of models only, `family` (§2.1) |

The bundle file has no name tag and no `description` (README §2): it is
never shown.

## 2. Entries

An entry is a mapping:

| Key | Required | Meaning |
|---|---|---|
| `preset` | yes | The preset, as a reference that accepts `file:` only (README §3) |
| `files` | no | Every other file the preset needs, each a reference that accepts `file:` only: a BASIC or program file, a machine-code file, a magnetic card, a floppy disk, a cassette and its WAV, a module definition |

- A path is relative to the folder of the bundle file and stays inside
  it.
- A preset is listed once, as a startup preset or as an example, never
  both.
- The name, the description and the models of an entry come from its
  preset (`preset-name`, else the file stem; `description`; `model`, else
  every model of its `family`).
- A bundled preset is reached by its path inside the bundle, its
  **bundle path** (`examples:<path>`, glossary).

### 2.1 `family`

`family: <model>` on a group names a family by any of its models, as in a
preset (`preset.md` §3.5). File ▸ Examples then has the group only while a
model of that family runs; a group without `family` is always there. When
every group is for another family, the menu item is disabled. Groups for
different families may have the same name.

```yaml
format: example-bundle
format-version: 1
startup:
  - preset: { file: pc1600/startup/default-pc1600.pc1600 }
groups:
  - group: BASIC
    family: PC-1600
    examples:
      - preset: { file: pc1600/basic/hanoi.pc1600 }
        files:
          - { file: pc1600/basic/hanoi.bas }
```

## 3. Checks

The test suite fails unless every listed file exists, and every file a
listed preset names is listed with it (or is a bundled medium or module
of the product), and every example of a group with `family` is for models
of that family.
