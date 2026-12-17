# Builds the pad button atlases (textures/RWGTA/ButtonIcons/pad_*.png, used by the Max Payne fixes and others) from the
# GTA IV Fusion Fix's pad icons.
# Usage: python resources/button-icons/generate.py <GTAIV.EFLC.FusionFix checkout>
# The outputs are checked in, so building the fixes doesn't need Python or Pillow.
import sys
from pathlib import Path
from PIL import Image

root = Path(__file__).resolve().parents[2]
iv = Path(sys.argv[1] if len(sys.argv) > 1 else root.parent / 'GTAIV.EFLC.FusionFix') / 'textures/pc/textures/buttons_360.wtd'
out_dir = root / 'textures/RWGTA/ButtonIcons'

# Pad icons, by position (A = the bottom face button), in atlas order
pad_icons = [
    ('A', 'a_butt'), ('B', 'b_butt'), ('X', 'x_butt'), ('Y', 'y_butt'),
    ('LB', 'lb_butt'), ('RB', 'rb_butt'), ('LT', 'lt_butt'), ('RT', 'rt_butt'),
    ('LS', 'lstick_none'), ('RS', 'rstick_none'), ('Back', 'back_butt'), ('Start', 'start_butt'),
    ('DPadUp', 'dpad_up'), ('DPadDown', 'dpad_down'), ('DPadLeft', 'dpad_left'), ('DPadRight', 'dpad_right'),
    ('DPad', 'dpad_all'), ('DPadUpDown', 'dpad_updown'), ('DPadLeftRight', 'dpad_leftright'),
    ('LeftStick', 'lstick_all'), ('LeftStickUpDown', 'lstick_updown'), ('LeftStickLeftRight', 'lstick_leftright'),
    ('LeftStickUp', 'lstick_up'), ('LeftStickDown', 'lstick_down'),
    ('RightStick', 'rstick_all'), ('RightStickUpDown', 'rstick_updown'), ('RightStickLeftRight', 'rstick_leftright'),
]
pad_sets = [('xbox', ''), ('playstation', 'ps4_'), ('nintendo', 'switch_')]

out_dir.mkdir(parents=True, exist_ok=True)
for set_name, prefix in pad_sets:
    atlas = Image.new('RGBA', (512, 256))
    for i, (_, name) in enumerate(pad_icons):
        im = Image.open(iv / (prefix + name + '.dds')).convert('RGBA').resize((64, 64), Image.LANCZOS)
        atlas.paste(im, ((i % 8) * 64, (i // 8) * 64))
    atlas.save(out_dir / ('pad_%s.png' % set_name), optimize=True)

print(len(pad_icons), 'pad icons in', len(pad_sets), 'atlases')
