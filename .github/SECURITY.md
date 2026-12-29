<div align="center">

<h1>Security Policy</h1>

<p>
  Sensitive surfaces and vulnerability reporting for <strong>Laque</strong>.
</p>

<p>
  <a href="https://github.com/quatermeow/Laque/blob/main/README.md">← README</a> &nbsp;·&nbsp;
  <a href="https://github.com/quatermeow/Laque/blob/main/.github/CONTRIBUTING.md">Contributing</a> &nbsp;·&nbsp;
  <strong>Security</strong>
</p>

</div>

---

## Sensitive Surfaces

Because Laque ships zero-dependency parsers and native OS/GPU bindings, please pay special attention to bugs involving untrusted input in:

- **TrueType / `.ttc` font parser** (`src/text/ttf/`) — out-of-bounds table reads, malformed glyph outlines, integer overflows, or excessive allocations.
- **PNG / DEFLATE codec** (`src/render/pngcodec.cpp`, `src/render/pngenc.cpp`) — crafted chunks, filter/dimension overflows, or Huffman stream corruption.
- **Shared-library C ABI** (`include/laquec.h`, `src/capi/`) — buffer length handling, `structSize` validation, and opaque handle lifetime.
- **Platform & URL/path helpers** (`src/platform/`) — command invocation, clipboard decoding, and file dialog path handling.
- **Custom shader loading** (`src/render/`) — invalid HLSL/GLSL handling across backends.

## Reporting a Vulnerability

Do **not** disclose potential vulnerabilities in public issues, discussions, or pull requests.

1. Open a private report via [GitHub Security Advisories](https://github.com/quatermeow/Laque/security/advisories/new).
2. Include the affected version, OS/platform, graphics backend, minimal reproduction steps or proof-of-concept input, and expected vs. actual behavior.
3. Keep details private until a fix is released in the next `vX.Y` tag.

## Response Process

- We aim to acknowledge reports within a few days and validate reproducibility quickly.
- Valid issues are patched directly on `main` and shipped in the next `vX.Y` source release with credit if you want it.
- Non-security bugs and crashes without security impact can be filed as regular GitHub issues.
