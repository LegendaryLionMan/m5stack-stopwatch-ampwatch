"""tools/render_branding.py — Generate 1120x360 @ 2x (2240x720) 04. Documentation/header-banner.png.

Renders a crisp dark-midnight & glowing-gold/green hero banner featuring the real
468x468 AMP Watch Winamp bezel PNG (`qa_screenshots/01_amp_live.png`) inside a
StopWatch C152 round chassis on the right.

Uses Playwright when available and falls back to headless Chrome or Edge.
"""
from __future__ import annotations

import argparse
import base64
import html
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
from typing import Any

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_CONFIG_PATH = ROOT / "tools" / "branding.json"
DEFAULT_OUT_PATH = ROOT / "04. Documentation" / "header-banner.png"


def default_branding_config() -> dict[str, Any]:
    return {
        "eyebrow": "M5STACK STOPWATCH C152 · ESP32-S3R8 · WINAMP BASE-2.91",
        "title_white": "AMP",
        "title_gold": "WATCH",
        "subtitle": "Pure Wi-Fi Web Radio Wearable",
        "description": (
            "46+46 Bass/Treble bezel bars, 1/3 s bitmap marquee, 256 KiB OPI PSRAM "
            "dual-task streaming, 4-preset EQ, and zero-CDN USB/SoftAP control."
        ),
        "pills": [
            {"label": "468×468 AMOLED", "tone": "sky"},
            {"label": "MP3 / AAC · ESP32-S3", "tone": "teal"},
            {"label": "256 KiB PSRAM Ring", "tone": "mint"},
            {"label": "v1.1.0 · MIT", "tone": "gold"},
        ],
        "version": "1.1.0",
        "dial_image": "qa_screenshots/01_amp_live.png",
    }


def load_branding_config(config_path: Path = DEFAULT_CONFIG_PATH) -> dict[str, Any]:
    base = default_branding_config()
    if config_path.is_file():
        loaded = json.loads(config_path.read_text(encoding="utf-8"))
        if isinstance(loaded, dict):
            base.update(loaded)
    return base


def browser_path() -> str:
    candidates = [
        os.environ.get("STOPWATCH_CHROME"),
        *(shutil.which(name) for name in (
            "google-chrome", "chromium", "chromium-browser", "microsoft-edge", "chrome",
        )),
        "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
    ]
    for name in ("ProgramFiles", "ProgramFiles(x86)", "LOCALAPPDATA"):
        if folder := os.environ.get(name):
            candidates.extend(str(Path(folder) / vendor_path) for vendor_path in (
                "Google/Chrome/Application/chrome.exe",
                "Microsoft/Edge/Application/msedge.exe",
            ))
    for candidate in candidates:
        if candidate and Path(candidate).is_file():
            return candidate
    raise ValueError("Install Chrome/Edge/Chromium, or set STOPWATCH_CHROME to its executable.")


def _dial_data_uri(cfg: dict[str, Any]) -> str:
    rel = str(cfg.get("dial_image", "qa_screenshots/01_amp_live.png"))
    img_path = (ROOT / rel).resolve()
    if not img_path.is_file():
        raise FileNotFoundError(f"Dial image not found: {img_path}")
    encoded = base64.b64encode(img_path.read_bytes()).decode("ascii")
    return f"data:image/png;base64,{encoded}"


def build_banner_html(cfg: dict[str, Any]) -> str:
    eyebrow = html.escape(str(cfg.get("eyebrow", "")))
    title_white = html.escape(str(cfg.get("title_white", "AMP")))
    title_gold = html.escape(str(cfg.get("title_gold", "")))
    subtitle = html.escape(str(cfg.get("subtitle", "")))
    desc = html.escape(str(cfg.get("description", "")))
    dial_src = _dial_data_uri(cfg)

    pills = cfg.get("pills") or []
    pill_html = "\n".join(
        f'<span class="pill {html.escape(str(p.get("tone", "sky")))}">'
        f'{html.escape(str(p.get("label", "")))}</span>'
        for p in pills[:4]
    )

    title_html = f'<span class="white">{title_white}</span>'
    if title_gold:
        title_html += f' <span class="gold">{title_gold}</span>'

    title_len = len(str(cfg.get("title_white", ""))) + len(str(cfg.get("title_gold", "")))
    title_size = 54 if title_len <= 14 else (46 if title_len <= 22 else 38)

    return f"""<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<style>
  * {{ box-sizing: border-box; margin: 0; padding: 0; }}
  html, body {{
    width: 1120px;
    height: 360px;
    overflow: hidden;
    background: #070b16;
    font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, Inter, sans-serif;
  }}
  .banner {{
    position: relative;
    width: 1120px;
    height: 360px;
    border-radius: 20px;
    overflow: hidden;
    background:
      radial-gradient(circle at 81% 50%, rgba(0, 255, 59, 0.16) 0%, rgba(240, 197, 60, 0.12) 34%, transparent 62%),
      radial-gradient(circle at 12% 88%, rgba(0, 255, 59, 0.10) 0%, transparent 48%),
      linear-gradient(135deg, #070b16 0%, #0d162c 56%, #11182d 100%);
    border: 1.5px solid rgba(148, 163, 184, 0.24);
    display: flex;
    align-items: center;
    justify-content: space-between;
    padding: 0 46px 0 48px;
  }}
  .grid-overlay {{
    position: absolute;
    inset: 0;
    pointer-events: none;
    background-image:
      linear-gradient(rgba(148, 163, 184, 0.05) 1px, transparent 1px),
      linear-gradient(90deg, rgba(148, 163, 184, 0.05) 1px, transparent 1px);
    background-size: 32px 32px;
  }}
  .left {{
    position: relative;
    z-index: 2;
    max-width: 650px;
  }}
  .eyebrow {{
    font-size: 12px;
    font-weight: 800;
    letter-spacing: 2.1px;
    text-transform: uppercase;
    color: #5eead4;
    margin-bottom: 10px;
  }}
  .title {{
    font-size: {title_size}px;
    font-weight: 900;
    line-height: 1.03;
    letter-spacing: -1px;
    margin-bottom: 12px;
    white-space: nowrap;
  }}
  .title .white {{ color: #ffffff; }}
  .title .gold {{
    color: #f0c53c;
    font-style: italic;
    text-shadow: 0 0 28px rgba(240, 197, 60, 0.36);
  }}
  .subtitle {{
    font-size: 19px;
    font-weight: 700;
    color: #f1f5f9;
    margin-bottom: 10px;
  }}
  .desc {{
    font-size: 14px;
    line-height: 1.52;
    color: #94a3b8;
    margin-bottom: 22px;
    max-width: 590px;
  }}
  .pills {{
    display: flex;
    flex-wrap: nowrap;
    gap: 8px;
  }}
  .pill {{
    padding: 6px 11px;
    border-radius: 999px;
    font-size: 11.5px;
    font-weight: 700;
    letter-spacing: 0.15px;
    border: 1.4px solid;
    white-space: nowrap;
  }}
  .pill.sky  {{ color: #7dd3fc; border-color: rgba(56, 189, 248, 0.55); background: rgba(14, 116, 144, 0.22); }}
  .pill.teal {{ color: #5eead4; border-color: rgba(45, 212, 191, 0.55); background: rgba(17, 94, 89, 0.24); }}
  .pill.mint {{ color: #86efac; border-color: rgba(74, 222, 128, 0.62); background: rgba(20, 83, 45, 0.28); }}
  .pill.gold {{ color: #fde047; border-color: rgba(250, 204, 21, 0.64); background: rgba(113, 63, 18, 0.30); }}

  .right {{
    position: relative;
    z-index: 2;
    width: 316px;
    height: 316px;
    display: flex;
    align-items: center;
    justify-content: center;
    flex-shrink: 0;
  }}
  .bezel {{
    position: relative;
    width: 312px;
    height: 312px;
    border-radius: 50%;
    background: linear-gradient(155deg, #1f293d 0%, #080c15 65%, #161d2e 100%);
    border: 2.5px solid rgba(74, 222, 128, 0.42);
    box-shadow:
      0 22px 46px rgba(0, 0, 0, 0.78),
      0 0 42px rgba(0, 255, 59, 0.18),
      inset 0 0 0 4px rgba(240, 197, 60, 0.24);
    display: flex;
    align-items: center;
    justify-content: center;
  }}
  .bezel-lug {{
    position: absolute;
    width: 12px;
    height: 40px;
    border-radius: 4px;
    background: linear-gradient(180deg, #475569, #1e293b);
    border: 1px solid rgba(148, 163, 184, 0.42);
  }}
  .bezel-lug.left {{ left: -8px; top: 50%; transform: translateY(-50%); }}
  .bezel-lug.right {{ right: -8px; top: 50%; transform: translateY(-50%); }}
  .dial-wrap {{
    width: 288px;
    height: 288px;
    border-radius: 50%;
    overflow: hidden;
    background: #000000;
    border: 2px solid #2b3446;
    display: flex;
    align-items: center;
    justify-content: center;
  }}
  .dial-img {{
    width: 100%;
    height: 100%;
    object-fit: cover;
    display: block;
  }}
</style>
</head>
<body>
  <div class="banner">
    <div class="grid-overlay"></div>
    <div class="left">
      <div class="eyebrow">{eyebrow}</div>
      <div class="title">{title_html}</div>
      <div class="subtitle">{subtitle}</div>
      <div class="desc">{desc}</div>
      <div class="pills">
        {pill_html}
      </div>
    </div>
    <div class="right">
      <div class="bezel">
        <div class="bezel-lug left"></div>
        <div class="bezel-lug right"></div>
        <div class="dial-wrap">
          <img class="dial-img" src="{dial_src}" alt="AMP Watch Dial">
        </div>
      </div>
    </div>
  </div>
</body>
</html>
"""


def _render_with_playwright(html_content: str, out_path: Path) -> bool:
    try:
        from playwright.sync_api import sync_playwright
    except ImportError:
        return False

    try:
        with sync_playwright() as p:
            browser = p.chromium.launch()
            page = browser.new_page(viewport={"width": 1120, "height": 360}, device_scale_factor=2)
            page.set_content(html_content, wait_until="load")
            page.wait_for_timeout(150)
            page.screenshot(path=str(out_path))
            browser.close()
        return True
    except Exception:
        return False


def _render_with_chromium_cli(html_content: str, out_path: Path) -> None:
    chrome = browser_path()
    with tempfile.TemporaryDirectory(prefix="ampwatch-banner-") as temp:
        directory = Path(temp)
        page_file = directory / "banner.html"
        page_file.write_text(html_content, encoding="utf-8")
        subprocess.run(
            [
                chrome,
                "--headless",
                "--disable-gpu",
                "--disable-background-networking",
                f"--user-data-dir={directory / 'profile'}",
                "--window-size=1120,360",
                "--force-device-scale-factor=2",
                "--hide-scrollbars",
                f"--screenshot={out_path}",
                page_file.as_uri(),
            ],
            check=True,
            capture_output=True,
            timeout=45,
        )
    if not out_path.is_file() or out_path.stat().st_size == 0:
        raise ValueError(f"Headless browser did not produce banner image at {out_path}")


def render_banner(
    *,
    config_path: Path = DEFAULT_CONFIG_PATH,
    out_path: Path = DEFAULT_OUT_PATH,
    overrides: dict[str, Any] | None = None,
) -> Path:
    cfg = load_branding_config(config_path)
    if overrides:
        for key, value in overrides.items():
            if value is not None:
                cfg[key] = value
    out_path.parent.mkdir(parents=True, exist_ok=True)
    html_content = build_banner_html(cfg)
    if not _render_with_playwright(html_content, out_path):
        _render_with_chromium_cli(html_content, out_path)
    return out_path


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Render 1120x360 @ 2x (2240x720) 04. Documentation/header-banner.png")
    parser.add_argument("--config", type=Path, default=DEFAULT_CONFIG_PATH)
    parser.add_argument("--out", type=Path, default=DEFAULT_OUT_PATH)
    parser.add_argument("--eyebrow", default=None)
    parser.add_argument("--title-white", default=None)
    parser.add_argument("--title-gold", default=None)
    parser.add_argument("--subtitle", default=None)
    parser.add_argument("--desc", default=None)
    parser.add_argument("--version", default=None)
    args = parser.parse_args(argv)

    overrides = {
        "eyebrow": args.eyebrow,
        "title_white": args.title_white,
        "title_gold": args.title_gold,
        "subtitle": args.subtitle,
        "description": args.desc,
        "version": args.version,
    }
    out = render_banner(config_path=args.config, out_path=args.out, overrides=overrides)
    print(f"Rendered {out} ({out.stat().st_size:,} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
