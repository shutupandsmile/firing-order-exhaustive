# Puts the page, the styles, the scripts and engine.wasm into one file: index.html. Run wasm.sh first when the C++ or the pack changed.
import base64, gzip, json, os, sys
here = os.path.dirname(os.path.abspath(__file__))
def read(name): return open(os.path.join(here, name), encoding='utf-8').read()
NO_PACK = {'title': '', 'cars': [], 'carsTitle': '', 'carsNote': '', 'enginesTitle': '', 'gravity': 9.81, 'about': [], 'vanilla': None, 'motors': {}}
packed = os.path.exists(os.path.join(here, 'pack', 'pack.json'))
pack = {**NO_PACK, **json.loads(read('pack/pack.json'))} if packed else NO_PACK
scripts = ['page/core.js', 'page/engine-worker.js', 'page/queue-worklet.js', 'page/sound.js', 'page/cars.js', *(['pack/bodies.js'] if packed else []), 'page/gears.js', 'page/panels.js', 'page/motors.js', 'page/parts.js', 'page/ground.js', 'page/scene.js', 'page/yours.js', 'page/main.js']
title = 'EXHAUSTive Engine Sandbox' + (': ' + pack['title'] if pack['title'] else '')
wasm = base64.b64encode(gzip.compress(open(os.path.join(here, 'engine.wasm'), 'rb').read(), 9, mtime=0)).decode()
data = json.dumps({**json.loads(read('page/data.json')), 'pack': pack}, ensure_ascii=False, separators=(',', ':')).replace('</', '<\\/')
body = read('page/body.html').replace('@@LICENSE@@', read('../LICENSE').replace('&', '&amp;').replace('<', '&lt;'))
page = ['<!doctype html>\n<html lang="en">\n<meta charset="utf-8">\n<meta name="viewport" content="width=device-width,initial-scale=1">\n<title>', title, '</title>\n<style>\n', read('page/style.css'), '</style>\n', body,
        '<script type="application/json" id="data">', data, '</script>\n<script type="text/plain" id="wasm">', wasm, '</script>\n<script>\n', *map(read, scripts), '</script>\n</html>\n']
out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, 'index.html')
open(out, 'w', encoding='utf-8', newline='\n').write(''.join(page)); print(out, os.path.getsize(out) // 1024, 'KB')
