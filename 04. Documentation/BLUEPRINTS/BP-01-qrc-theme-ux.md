# BP-01: QRC Light/Dark SVG Theme Toggle & Offline UX Pack

- **Blueprint-ID:** `BP-01`
- **Blueprint-Version:** `1.2`
- **Applies-To:** `quick-reference.html` and `companion/index.html` (all StopWatch apps)

This blueprint upgrades an app's offline Owner Quick Reference Card (`quick-reference.html`) and optional setup companion with accessible light/dark theming and day-to-day setup ergonomics without adding external CDNs or breaking 1-page print output.

---

## 1. Semantic Light/Dark CSS Tokens

Add dark tokens under **both** system preference (`@media screen and (prefers-color-scheme: dark)` scoped to `:root:not([data-theme="light"])`) and explicit override (`:root[data-theme="dark"]`). Force light tokens inside `@media print`.

```css
:root {
  color-scheme: light;
  --bg: #f3f6fa;
  --surface: #ffffff;
  --surface-alt: #eef3fb;
  --ink: #111822;
  --heading: #162844;
  --muted: #4b5a6d;
  --border: #c9d5e6;
  --blue: #226be0;
}
@media screen and (prefers-color-scheme: dark) {
  :root:not([data-theme="light"]) {
    color-scheme: dark;
    --bg: #0b1220;
    --surface: #131c2e;
    --surface-alt: #1a263d;
    --ink: #e6eef9;
    --heading: #dbeafe;
    --muted: #9eb0c8;
    --border: #324461;
  }
}
:root[data-theme="dark"] {
  color-scheme: dark;
  --bg: #0b1220;
  --surface: #131c2e;
  --surface-alt: #1a263d;
  --ink: #e6eef9;
  --heading: #dbeafe;
  --muted: #9eb0c8;
  --border: #324461;
}
@media print {
  :root { color-scheme: light; --bg: #fff; --surface: #fff; --surface-alt: #f8fafc; --ink: #0f172a; --heading: #0f172a; --muted: #475569; --border: #cbd5e1; }
  .theme-btn { display: none !important; }
}
```

If the page embeds a numbered screen map block (`.llm-map`), add light/dark override rules **outside** `<!-- screen-style:start -->` .. `<!-- screen-style:end -->` so visual-audit tools keep the managed block intact.

---

## 2. Accessible `44×44 px` Sun/Moon SVG Theme Button

Place one button in the top navigation or hero actions bar. Mark **both** inline SVGs `aria-hidden="true"` so `tools/check_documentation.py` accepts them cleanly.

```html
<button id="btn-theme" type="button" class="btn sec theme-btn" onclick="toggleTheme()"
        aria-label="Switch to dark mode" aria-pressed="false" title="Switch to dark mode">
  <svg class="icon-moon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">
    <path d="M21 12.79A9 9 0 1 1 11.21 3 7 7 0 0 0 21 12.79z"/>
  </svg>
  <svg class="icon-sun" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">
    <circle cx="12" cy="12" r="5"/><line x1="12" y1="1" x2="12" y2="3"/><line x1="12" y1="21" x2="12" y2="23"/>
    <line x1="4.22" y1="4.22" x2="5.64" y2="5.64"/><line x1="18.36" y1="18.36" x2="19.78" y2="19.78"/>
    <line x1="1" y1="12" x2="3" y2="12"/><line x1="21" y1="12" x2="23" y2="12"/>
    <line x1="4.22" y1="19.78" x2="5.64" y2="18.36"/><line x1="18.36" y1="5.64" x2="19.78" y2="4.22"/>
  </svg>
</button>
```

**Hotspot storage rule:** When running on the watch's SoftAP origin (`http://192.168.4.1`), keep `localStorage` and `sessionStorage` completely empty (`length === 0`). Only persist theme preference when not on the hotspot origin and wrap storage calls in `try { ... } catch (_) {}`.

---

## 3. Recommended Offline UX Controls

1. **Unsaved-changes dirty badge (`.dirty-pill` + `.unsaved`)**: Show an amber `Unsaved changes` pill and outline the Save button whenever any form field, preset list, or Wi-Fi list item is edited. Clear after a confirmed watch save or reload.
2. **Password show/hide toggles (`.pw-wrap` + `.eye-btn`)**: Pair every password input (HTTP Setup Key, Wi-Fi password) with a `>= 44×44 px` toggle button updating `input.type` and `aria-pressed`.
3. **Clickable Wi-Fi scan chips (`.scan-chips` + `.scan-chip`)**: Populate nearby SSIDs returned from `/api/scan` as clickable rounded pills (plus `<datalist>`) that fill the SSID field in one tap.
4. **Password-free JSON Backup / Restore**: Export settings, presets, and saved Wi-Fi SSIDs (strictly **omitting** Wi-Fi passwords and SoftAP keys) to a downloadable `.json` file. Import merges SSIDs without wiping stored passwords for unchanged networks and marks the form dirty.
5. **`.txt` Live Log Export & Header Snippet Copy**: Add a button downloading the live log ring as a timestamped `.txt` file, plus a `Copy Snippet` button next to the offline `watch_config.h` preview (`navigator.clipboard.writeText` with text-selection fallback).
6. **USB-only SoftAP QR SVG Card**: When connected via **USB Serial** and `get_status` reports `ap === true` with `ap_pass` / `setup_key`, render an inline `WIFI:T:WPA;S:<ssid>;P:<pass>;;` QR code SVG (`aria-label="Watch Wi-Fi hotspot QR code"`). **Never** expose `ap_pass` or `setup_key` over HTTP `/api/status`.
7. **World City / Timezone `<optgroup>` Dropdown & Offline Browser IANA → POSIX TZ Detection**:
   - Group a 34-city catalog (`Europe`, `Americas`, `Asia & Pacific`, `Middle East & Africa`) inside `<select id="cfg-city-preset">` with `<optgroup>` headings, filling dial label, optional `lat`/`lon`, and POSIX `TZ`.
   - Pair with a `Use Browser Timezone` button (or `Use My Location` for weather apps) reading `Intl.DateTimeFormat().resolvedOptions().timeZone` through an offline `IANA_TO_POSIX_TZ` dictionary (zero external APIs). Sync the dropdown on config load, backup import, and manual city/TZ edits.
   - Mirror a compact 14-city `<select id="city_preset">` inside embedded SoftAP portal HTML (`kPortalHtml`).
8. **Live Telemetry Auto-Refresh Toggle**: Add an `Auto-Refresh: OFF / ON (2s)` button with `aria-pressed` in the Live Telemetry tab. Guard polling with an `autoRefreshInFlight` flag so slow USB/HTTP responses never overlap, and call `stopAutoRefresh()` whenever USB or HTTP disconnects.
9. **Keyboard Shortcuts**: Add a `document.addEventListener('keydown', ...)` handler supporting `Ctrl/Cmd+S` (save config when the Setup tab is active), `Alt+1..N` (switch tabs via `switchToTab()`), and `Esc` (cancel active Wi-Fi row edit). Avoid intercepting plain single-letter simulator shortcuts when focus is inside `INPUT`, `TEXTAREA`, or `SELECT`.

---

## 4. Verification Checklist

- [ ] `python tools/check_documentation.py` reports `0` broken links, missing `alt`, or unlabeled `<svg>`.
- [ ] `python tools/check_owner_card.py` passes (0 px overflow at 390 px / 1120 px, clean PDF print).
- [ ] `python tools/security_audit.py` reports `0` findings (no CDNs, no secrets in backup export).
- [ ] `node --test "03. Testing/companion/companion.test.cjs"` passes (when companion exists), including hotspot `localStorage.length === 0`.
- [ ] Record adoption: `python tools/project.py blueprints --mark BP-01`.

---

## 5. Machine-Verifiable Requirements

```json bp-verify
{
  "checks": [
    {
      "label": "quick-reference.html implements theme toggle, world TZ, auto-refresh, backup, QR, and shortcuts",
      "paths": ["quick-reference.html"],
      "patterns": [
        "id=\"btn-theme\"",
        "function toggleTheme",
        "id=\"cfg-city-preset\"",
        "IANA_TO_POSIX_TZ",
        "id=\"btn-auto-refresh\"",
        "autoRefreshInFlight",
        "stopAutoRefresh",
        "exportConfigBackup",
        "importConfigBackup",
        "downloadLogs",
        "copyHeaderSnippet",
        "WIFI:T:WPA",
        "addEventListener\\(\\s*['\"]keydown['\"]",
        "ctrlKey",
        "altKey",
        "Escape"
      ]
    },
    {
      "label": "device_portal.cpp includes compact city_preset dropdown",
      "paths": [
        "src/hw/device_portal.cpp",
        "02. Implementation/firmware/src/hw/device_portal.cpp"
      ],
      "patterns": ["city_preset"]
    }
  ]
}
```
