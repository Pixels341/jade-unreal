# blender -b -P pictures.py -- <folder with .webp> <where to> : the pictures of the outfits as .jpg, the color and the roughness apart
import bpy, numpy as np, os, sys
src, to = sys.argv[sys.argv.index('--') + 1:]
render = bpy.context.scene.render.image_settings
render.file_format, render.quality = 'JPEG', 92
count = 0


def save(name, pixels, w, h):
    n = bpy.data.images.new(name, w, h)
    n.colorspace_settings.name = 'Non-Color'
    n.pixels.foreach_set(pixels.ravel()); n.filepath_raw = os.path.join(to, name + '.jpg'); n.file_format = 'JPEG'
    n.save(quality=92); bpy.data.images.remove(n)


for f in sorted(os.listdir(src)):
    name = f[:-5]
    if not f.endswith('.webp') or os.path.exists(os.path.join(to, name + '.jpg')): continue
    i = bpy.data.images.load(os.path.join(src, f)); i.colorspace_settings.name = 'Non-Color'; i.alpha_mode = 'CHANNEL_PACKED'
    w, h = i.size
    p = np.empty(w * h * 4, np.float32); i.pixels.foreach_get(p); p = p.reshape(h, w, 4); a = p[:, :, 3].copy(); p[:, :, 3] = 1
    save(name, p, w, h)
    if not name.startswith('o_relief'):
        small = a[:h // 8 * 8, :w // 8 * 8].reshape(h // 8, 8, w // 8, 8).mean((1, 3)); g = np.zeros((h // 8, w // 8, 4), np.float32); g[:, :, 1] = small; g[:, :, 3] = 1
        save(name + '_mr', g, w // 8, h // 8)
    bpy.data.images.remove(i); count += 1
print('pictures', count)
