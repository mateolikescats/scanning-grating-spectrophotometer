# Script previo a la compilación (PlatformIO): comprime con gzip los archivos de ../../app
# y genera app_files.h en la carpeta de compilación, para que el ESP32 sirva la app.
import gzip, os
Import("env")  # noqa: F821  (lo define PlatformIO)

proj = env.subst("$PROJECT_DIR")
app_dir = os.path.normpath(os.path.join(proj, "..", "..", "app"))
gen_dir = os.path.join(env.subst("$BUILD_DIR"), "gen")
os.makedirs(gen_dir, exist_ok=True)

MIME = {".html": "text/html; charset=utf-8", ".js": "application/javascript", ".css": "text/css",
        ".webmanifest": "application/manifest+json", ".svg": "image/svg+xml", ".png": "image/png"}

out = ["// Generado por embed_app.py: no editar.", "#pragma once", "#include <stdint.h>", "#include <stddef.h>",
       "struct AppFile { const char *path; const char *mime; const uint8_t *data; size_t len; };"]
entries = []
for i, name in enumerate(sorted(os.listdir(app_dir))):
    ext = os.path.splitext(name)[1]
    if ext not in MIME:
        continue
    raw = open(os.path.join(app_dir, name), "rb").read()
    gz = gzip.compress(raw, 9, mtime=0)
    out.append("static const uint8_t app_f%d[] = {%s};" % (i, ",".join(str(b) for b in gz)))
    entries.append('{"/%s", "%s", app_f%d, %d}' % (name, MIME[ext], i, len(gz)))
out.append("static const AppFile APP_FILES[] = {%s};" % ", ".join(entries))
out.append("static const size_t APP_FILES_N = %d;" % len(entries))
text = "\n".join(out) + "\n"

path = os.path.join(gen_dir, "app_files.h")
if not os.path.exists(path) or open(path).read() != text:
    open(path, "w").write(text)
    print("embed_app: %d archivos de %s" % (len(entries), app_dir))
env.Append(CPPPATH=[gen_dir])
