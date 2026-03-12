#!/usr/bin/env python3
"""Generate 4-bit alpha bitmap font data from a rendered TTF/system font.
Uses PIL/Pillow to rasterize glyphs into grayscale bitmaps.
Output: C source with packed 4-bit alpha data (2 pixels per byte).
"""
import sys
import os

try:
    from PIL import Image, ImageDraw, ImageFont
except ImportError:
    print("pip install Pillow", file=sys.stderr)
    sys.exit(1)

def render_glyph(font, ch, size):
    """Render a single character, return (width, height, alpha_rows)."""
    # Get bounding box
    bbox = font.getbbox(ch)
    if not bbox:
        return (0, size, [])

    # Render with padding
    img = Image.new('L', (size * 2, size * 2), 0)
    draw = ImageDraw.Draw(img)
    draw.text((0, 0), ch, fill=255, font=font)

    # Crop to content
    bbox = img.getbbox()
    if not bbox:
        return (size // 3, size, [[0] * (size // 3)] * size)

    img = img.crop((0, 0, bbox[2], size))
    w, h = img.size

    # Convert to 4-bit alpha (0-15)
    pixels = []
    for y in range(h):
        row = []
        for x in range(w):
            val = img.getpixel((x, y))
            row.append(val >> 4)  # 8-bit → 4-bit
        pixels.append(row)

    return (w, h, pixels)

def pack_4bit(pixels, w, h):
    """Pack 4-bit alpha values: 2 pixels per byte, high nibble first."""
    data = []
    for y in range(h):
        row = pixels[y] if y < len(pixels) else [0] * w
        for x in range(0, w, 2):
            hi = row[x] if x < len(row) else 0
            lo = row[x + 1] if x + 1 < len(row) else 0
            data.append((hi << 4) | lo)
    return bytes(data)

def generate_font(name, size, chars, font_path=None):
    """Generate C source for a bitmap font."""
    if font_path:
        font = ImageFont.truetype(font_path, size)
    else:
        # Try common monospace fonts
        for fname in ['/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',
                      '/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',
                      '/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf',
                      '/usr/share/fonts/TTF/DejaVuSans-Bold.ttf']:
            if os.path.exists(fname):
                font = ImageFont.truetype(fname, size)
                break
        else:
            font = ImageFont.load_default()

    glyphs = {}
    for ch in chars:
        w, h, pixels = render_glyph(font, ch, size)
        if w % 2:
            # Pad to even width for 4-bit packing
            for row in pixels:
                row.append(0)
            w += 1
        packed = pack_4bit(pixels, w, h)
        glyphs[ch] = (w, h, packed)

    # Generate C source
    lines = []
    lines.append(f'/* Auto-generated font: {name} {size}px */')
    lines.append(f'/* Characters: {chars} */')
    lines.append('#include <stdint.h>')
    lines.append('')

    char_names = {
        ':': 'colon', ' ': 'space', '.': 'dot', ',': 'comma',
        '-': 'dash', '/': 'slash', '%': 'percent'
    }

    def safe_name(ch):
        return char_names.get(ch, ch)

    # Glyph data arrays
    for ch in chars:
        w, h, data = glyphs[ch]
        label = f'font_{name}_{safe_name(ch)}'
        lines.append(f'static const uint8_t {label}_data[] = {{')
        for i in range(0, len(data), 16):
            chunk = data[i:i+16]
            hex_str = ', '.join(f'0x{b:02X}' for b in chunk)
            lines.append(f'    {hex_str},')
        lines.append('};')
        lines.append('')

    # Glyph table
    lines.append(f'typedef struct {{ uint8_t ch; uint8_t w; uint8_t h; const uint8_t *data; }} font_glyph_t;')
    lines.append('')
    lines.append(f'const font_glyph_t font_{name}_glyphs[] = {{')
    for ch in chars:
        w, h, data = glyphs[ch]
        label = f'font_{name}_{safe_name(ch)}'
        # Escape single quote for C
        ch_esc = "\\'" if ch == "'" else ch
        lines.append(f"    {{ '{ch_esc}', {w}, {h}, {label}_data }},")
    lines.append('};')
    lines.append('')
    lines.append(f'#define FONT_{name.upper()}_COUNT {len(chars)}')
    lines.append(f'#define FONT_{name.upper()}_HEIGHT {size}')
    lines.append('')

    return '\n'.join(lines)


def generate_header(name, size, chars):
    """Generate C header."""
    lines = []
    lines.append(f'#ifndef FONT_{name.upper()}_H')
    lines.append(f'#define FONT_{name.upper()}_H')
    lines.append('')
    lines.append('#include <stdint.h>')
    lines.append('')
    lines.append(f'typedef struct {{ uint8_t ch; uint8_t w; uint8_t h; const uint8_t *data; }} font_glyph_t;')
    lines.append('')
    lines.append(f'extern const font_glyph_t font_{name}_glyphs[];')
    lines.append(f'#define FONT_{name.upper()}_COUNT {len(chars)}')
    lines.append(f'#define FONT_{name.upper()}_HEIGHT {size}')
    lines.append('')
    lines.append('#endif')
    return '\n'.join(lines)


if __name__ == '__main__':
    os.makedirs('fonts', exist_ok=True)

    # Large digits for watchface (48px)
    big_chars = '0123456789:'
    big_src = generate_font('big', 48, big_chars)
    with open('fonts/font_big.c', 'w') as f:
        f.write(big_src)

    # Small font for UI (16px)
    small_chars = '0123456789:ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz .,-/%'
    small_src = generate_font('small', 16, small_chars)
    with open('fonts/font_small.c', 'w') as f:
        f.write(small_src)

    print(f'Generated fonts/font_big.c ({len(big_chars)} glyphs, 48px)')
    print(f'Generated fonts/font_small.c ({len(small_chars)} glyphs, 16px)')
