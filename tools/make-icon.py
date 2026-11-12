"""Derive Windows branding resources from the approved transparent Cy logo."""
from pathlib import Path
from PIL import Image

root = Path(__file__).resolve().parents[1]
with Image.open(root / 'assets/branding/cydsize.png') as source:
    image = source.convert('RGBA').resize((256, 256), Image.Resampling.LANCZOS)
image.save(root / 'resources/cydsize-logo.png')
image.save(root / 'resources/cydsize.ico', sizes=[(16,16),(24,24),(32,32),(48,48),(64,64),(128,128),(256,256)])
