"""Label six unretouched renders from render_volume_comparison.py."""
from pathlib import Path
import sys
from PIL import Image, ImageDraw, ImageFont

directory = Path(sys.argv[1])
font_path = Path('C:/Windows/Fonts/malgun.ttf')
font = lambda size: ImageFont.truetype(str(font_path), size)
sheet = Image.new('RGB', (1680, 1160), '#eef1f3')
draw = ImageDraw.Draw(sheet)
draw.text((24, 14), '같은 원본 사진 · 실제 GLB 수정 전후', font=font(29), fill='#17212a')
for col, (view, title) in enumerate([('oblique', '사선'), ('side', '옆면 · 주둥이와 가슴 깊이'), ('top', '윗면 · 몸통 두께')]):
    draw.text((col*560+24, 61), title, font=font(23), fill='#344450')
    for row, label in enumerate(['before', 'after']):
        with Image.open(directory/f'{label}-{view}.png') as image:
            sheet.paste(image.convert('RGB'), (col*560, 102+row*518))
        draw.rectangle((col*560+14, 114+row*518, col*560+170, 154+row*518), fill='#f1f4f6')
        draw.text((col*560+25, 118+row*518), '수정 전' if row == 0 else '수정 후', font=font(24), fill='#17212a')
draw.text((24, 1131), '동일 조명·카메라 / 모델 긴 변을 같은 크기로 정규화 / 원본에서 잘린 앞발은 추정 한계가 남음', font=font(17), fill='#344450')
sheet.save(directory/'comparison.png')
print(directory/'comparison.png')
