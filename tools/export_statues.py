"""Build registered source art into loose D2R sprites (Pillow required)."""
from pathlib import Path
import argparse,hashlib,json,struct
from PIL import Image

def sprite(im: Image.Image) -> bytes:
    w, h = im.size
    return struct.pack('<4sHH8I', b'SpA1', 31, w, w, h, 0, 1, 0, 0, 0, 0) + im.tobytes()


def dc6(im: Image.Image, palette_bytes: bytes):
    # D2 palettes store BGR triples. Index zero is kept out of opaque runs.
    colors = [(palette_bytes[i+2], palette_bytes[i+1], palette_bytes[i]) for i in range(0, 768, 3)]
    palette = Image.new('P', (1, 1))
    palette.putpalette([v for rgb in colors for v in rgb])
    indexed = im.convert('RGB').quantize(palette=palette, dither=Image.Dither.FLOYDSTEINBERG)
    pixels = bytearray(indexed.tobytes())
    mask = im.getchannel('A').tobytes()
    rgba = im.tobytes()
    remap = {}
    for i, index in enumerate(pixels):
        if mask[i] >= 128 and index == 0:
            rgb = tuple(rgba[i*4:i*4+3])
            if rgb not in remap:
                remap[rgb] = min(range(1, 256), key=lambda j: sum((rgb[k]-colors[j][k])**2 for k in range(3)))
            pixels[i] = remap[rgb]
    encoded = bytearray()
    w, h = im.size
    for y in reversed(range(h)):
        x = 0
        while x < w:
            opaque = mask[y*w+x] >= 128
            count = 1
            while x+count < w and count < 127 and (mask[y*w+x+count] >= 128) == opaque:
                count += 1
            encoded.append(count if opaque else 128+count)
            if opaque:
                encoded.extend(pixels[y*w+x:y*w+x+count])
            x += count
        encoded.append(128)
    end = 28 + 32 + len(encoded) + 3
    data = struct.pack('<7I', 6, 1, 0, 0xEEEEEEEE, 1, 1, 28)
    data += struct.pack('<8I', 0, w, h, 0, 0, 0, end, len(encoded)) + encoded + b'\xee\xee\xee'
    # Independently decode the run stream and verify row order and transparency.
    decoded = bytearray(w*h)
    alpha = bytearray(w*h)
    cursor = 0
    for y in reversed(range(h)):
        x = 0
        while True:
            op = encoded[cursor]; cursor += 1
            if op == 128:
                break
            if op & 128:
                x += op & 127
            else:
                decoded[y*w+x:y*w+x+op] = encoded[cursor:cursor+op]
                alpha[y*w+x:y*w+x+op] = b'\xff'*op
                cursor += op; x += op
        if x != w:
            raise ValueError('DC6 row width failed')
    if cursor != len(encoded):
        raise ValueError('DC6 stream length failed')
    for i in range(w*h):
        if alpha[i] != (255 if mask[i] >= 128 else 0) or (alpha[i] and decoded[i] != pixels[i]):
            raise ValueError('DC6 pixel roundtrip failed')
    return data


def main():
    p=argparse.ArgumentParser();p.add_argument('--palette',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
    root=Path(__file__).resolve().parents[1]/'assets/statues'
    palette=a.palette.read_bytes()
    if len(palette)!=768:raise ValueError('Expected a 256-entry BGR palette')
    if a.output.resolve().is_relative_to(root.resolve()):raise ValueError('Build outside the source tree')
    for row in json.loads((root/'manifest.json').read_text(encoding='utf-8')):
        image=root/row['source_file'];i=row['id']
        if hashlib.sha256(image.read_bytes()).hexdigest()!=row['sha256']:raise ValueError('Source art checksum changed')
        with Image.open(image) as im:
            im.load()
            if im.mode!='RGBA' or im.height!=im.width*2:raise ValueError('Expected transparent 1:2 RGBA art')
            scale=lambda size:im.convert('RGBa').resize(size,Image.Resampling.LANCZOS).convert('RGBA')
            for suffix,size in [('.sprite',(98,196)),('.lowend.sprite',(49,98))]:
                target=a.output/f'hd/global/ui/items/misc/statue/statue_{i}{suffix}';target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(sprite(scale(size)))
            target=a.output/f'global/items/invgs{i}.dc6';target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(dc6(scale((28,56)),palette))
    print('Exported registered statue art.')
if __name__=='__main__':main()
