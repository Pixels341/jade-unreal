# blender -b -P station.py -- <folder with .webp> <where to> : pictures of surfaces as .png, upside down as the game has them
import bpy, numpy as np, os, sys
src, to = sys.argv[sys.argv.index('--') + 1:]
for f in sorted(os.listdir(src)):
    if not f.endswith('.webp'): continue
    i = bpy.data.images.load(os.path.join(src, f)); i.colorspace_settings.name = 'Non-Color'; i.alpha_mode = 'CHANNEL_PACKED'
    w, h = i.size; p = np.empty(w * h * 4, np.float32); i.pixels.foreach_get(p); p = p.reshape(h, w, 4)[::-1].copy(); p[:, :, 3] = 1
    n = bpy.data.images.new(f[:-5], w, h); n.colorspace_settings.name = 'Non-Color'; n.pixels.foreach_set(p.ravel())
    n.filepath_raw = os.path.join(to, f[:-5] + '.png'); n.file_format = 'PNG'; n.save(); print('picture', f, w, h)
