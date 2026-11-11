"""Build the app icon from CyDSize's simple vector mark."""
from pathlib import Path
from PIL import Image, ImageDraw
root = Path(__file__).resolve().parents[1]
image = Image.new('RGBA', (256, 256))
draw = ImageDraw.Draw(image)
draw.rounded_rectangle((0, 0, 255, 255), radius=56, fill='#142339')
draw.rounded_rectangle((48, 48, 116, 208), radius=16, fill='#5799ed')
draw.rounded_rectangle((136, 48, 208, 120), radius=16, fill='#63b9ce')
draw.rounded_rectangle((136, 140, 208, 208), radius=16, fill='#65b88b')
image.save(root / 'resources/cydsize.ico', sizes=[(16,16),(24,24),(32,32),(48,48),(64,64),(128,128),(256,256)])
