<div align="center">

<h1>AI &amp; Automation</h1>

<p>Canonical API surface, semantic JSON inspection, action injection, and shared-library automation for <strong>Laque v0.6</strong>.</p>

<p>
  <a href="../../README.md">← README</a> &nbsp;·&nbsp;
  <a href="guide.md">Guide</a> &nbsp;·&nbsp;
  <a href="api.md">API</a> &nbsp;·&nbsp;
  <a href="widgets.md">Widgets</a> &nbsp;·&nbsp;
  <a href="architecture.md">Architecture</a> &nbsp;·&nbsp;
  <strong>AI</strong>
</p>

</div>

---

A concise reference for automated UI agents and code generators targeting Laque `v0.6`.

## Canonical C++20 Surface

Use one canonical method per task to avoid layout or state ambiguity:

| Task | Canonical API |
|---|---|
| Containers | `ui.col(style, fn)`, `ui.row(style, fn)`, `ui.gridBox(style, cols, rows, fn)`, `ui.scroll(key, style, fn)` |
| Sizing | `.width(px)`, `.height(px)`, `.size(w, h)`, `.grow()`, `.growW()`, `.growH()`, `.minSize(w, h)`, `.maxSize(w, h)` |
| Spacing | `.padAll(v)`, `.padXY(x, y)`, `.padTRBL(t, r, b, l)`, `.m(v)`, `.spaced(gap)` |
| Alignment | `.center()`, `.between()`, `.alignMid()`, `.alignStart()`, `.alignEnd()`, `.stretch()` |
| Positioning | `.pinTop(v)`, `.pinRight(v)`, `.pinBottom(v)`, `.pinLeft(v)`, `.insetAll(v, layer)`, `.stickyTopPx(v)` |
| Surface | `.fill(c)`, `.fillV(top, bot)`, `.round(r)`, `.squircle(0.6f)`, `.bdr(w, c)`, `.shd(Shadow::soft(20))`, `.rim(t.rim)`, `.glass(BlurStyle::darkGlass(18.0f))`, `.clipped()`, `.z(layer)` |
| Text | `ui.text(str, TextStyle{}.sz(13).wt(Weight::Medium).col(t.text))`, `ui.textf(style, fmt, ...)` |
| IDs | Wrap loops in `ui.pushId(i); ... ui.popId();` or pass an explicit string key; enable `ui.setStrictIds(true)` during checks |

## Canonical Controls

- **Actions:** `button(ui, label, ButtonStyle{ .variant = BtnVariant::Primary })`, `iconButton(ui, key, icon)`.
- **Booleans:** `toggle(ui, label, boolVal)`, `checkbox(ui, label, boolVal)`, `chip(ui, key, text, boolVal)`.
- **Numbers:** `slider(ui, key, floatVal, minV, maxV, width)`, `rangeSlider(ui, key, lo, hi, minV, maxV, width)`, `dragFloat(ui, key, val)`.
- **Selection:** `segmented(ui, key, idx, items)`, `combo(ui, key, idx, items)`, `input(ui, key, stdString, InputStyle{})`.
- **Feedback:** `badge(ui, label, BadgeStyle{})`, `progressBar(ui, v01)`, `alert(ui, key, AlertKind::Info, title, detail)`, `spinner(ui)`.

## Semantic Inspection, UI Audit & Action Injection

Enable the accessibility tree to inspect, audit, and drive any Laque UI through the real event pipeline without pixel OCR:

```cpp
ui.setA11yEnabled(true);
ui.setStrictIds(true);

std::string json;
ui.dumpA11yJson(json);

std::string audit;
ui.auditUiJson(audit);

A11yNode saveNode{};
if (ui.findA11yByName("Save", saveNode, A11yRole::Button)) {
    ui.injectHover(saveNode.id);
}
ui.injectClickByName("Save", A11yRole::Button);
ui.injectScroll(400.0f, 300.0f, -3.0f);
ui.injectDrag(120.0f, 200.0f, 320.0f, 200.0f, 6);
ui.injectText("hello");
ui.injectKey(Key::Enter, ModNone);
```

`dumpA11yJson` returns:

```json
{
  "viewport": [1280.0, 800.0],
  "dpi": 1.00,
  "nodes": 42,
  "dupIds": 0,
  "focusedId": 0,
  "interactableCount": 8,
  "roleCounts": { "Button": 3, "Toggle": 2 },
  "items": [
    {
      "id": 123456789,
      "parent": 0,
      "role": "Button",
      "name": "Save",
      "value": "",
      "rect": [24.0, 88.0, 96.0, 32.0],
      "focused": false,
      "checked": false,
      "disabled": false,
      "interactive": true,
      "inViewport": true
    }
  ]
}
```

`auditUiJson` scores layout and accessibility health (`0..100`) and reports `duplicate_id`, `disabled_focused`, `zero_size`, `unnamed_interactive`, `out_of_bounds`, and sibling `overlap` issues:

```json
{
  "viewport": [1280.0, 800.0],
  "dpi": 1.00,
  "nodes": 42,
  "a11yNodes": 12,
  "dupIds": 0,
  "score": 100,
  "issueCount": 0,
  "issues": []
}
```

## Shared Library (`laque.dll` / `liblaque.so` / `liblaque.dylib`)

Load `laque.dll` (Windows), `liblaque.so` (Linux/Android), or `liblaque.dylib` (macOS) over C ABI v2 (`include/laquec.h`):

1. Verify `lqAbiVersion() == 2`.
2. Initialize descriptors with `lqDefaultAppConfig()`, `lqDefaultStyle()`, and `lqDefaultTextStyle()`.
3. Use `lqHeadlessCreate(w, h, dpi)`, `lqBeginFrame`, `lqEndFrame`, `lqFindA11yIdByName`, `lqInjectClick`, `lqInjectClickByName`, `lqInjectHover`, `lqInjectMove`, `lqInjectScroll`, `lqInjectDrag`, `lqPushEvent`, `lqDumpA11yJson`, and `lqAuditUiJson` for headless automation from Python, Rust, C#, Go, Node, or LuaJIT.
4. For windowed applications, use `lqAppCreate()`, `lqAppInit()`, and `lqAppRun()`.

---

<p align="center"><a href="architecture.md">← Architecture</a> &nbsp;·&nbsp; <a href="../../README.md">README</a></p>
