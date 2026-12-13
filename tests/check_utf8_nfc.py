"""Verify application text resources are valid UTF-8 with precomposed accents."""
from pathlib import Path
import unicodedata

root = Path(__file__).resolve().parents[1]
paths = sorted((root / "src/ui").glob("*.c"))
paths += sorted((root / "src/app").glob("*.c"))
paths += [root / "tests/font_samples.h", root / "tests/test_meshcore_typography.c",
          root / "tests/test_meshcore_model.c",
          root / "tools/fonts/charset.txt"]
for path in paths:
    text = path.read_text(encoding="utf-8")
    if not unicodedata.is_normalized("NFC", text):
        raise SystemExit(f"Not NFC: {path.relative_to(root)}")
print(f"UTF-8 NFC: {len(paths)} application text resources passed")
