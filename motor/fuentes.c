// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Fuentes instaladas en el sistema, para las que el PDF nombra y no trae (o trae rotas). MuPDF solo lleva las 14 normalizadas, y con
// cualquier otra pone una de ellas. Solo se usa la que se llama igual: familia y estilo.
#include "comun.h"
#include "fuentes.h"
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>

enum { NOMBRE = 128 };
// Letras y cifras de s[0..n), en minúsculas.
static size_t limpia(const char *s, size_t n, char r[NOMBRE]) {
    size_t k = 0;
    for (size_t i = 0; i < n; i++) if (isalnum((unsigned char)s[i])) { if (k >= NOMBRE - 1) return r[0] = 0; r[k++] = (char)tolower((unsigned char)s[i]); }
    r[k] = 0; return k;
}
static void sin_final(char *s, const char *f) { const size_t n = strlen(s), k = strlen(f); if (n > k && !strcmp(s + n - k, f)) s[n - k] = 0; }
// "ABCDEF+TimesNewRomanPS-BoldMT", "TimesNewRoman,Bold" -> "timesnewromanbold", que es también "Times New Roman Bold.ttf"
static int clave(const char *s, char r[NOMBRE]) {
    char e[NOMBRE] = ""; size_t i = 0; while (i < 6 && s[i] >= 'A' && s[i] <= 'Z') i++;
    if (i == 6 && s[6] == '+') s += 7;
    const size_t n = strcspn(s, ",-");
    if (!limpia(s, n, r)) return 0;
    sin_final(r, "mt"); sin_final(r, "ps");
    if (s[n]) {
        if (!limpia(s + n, strlen(s + n), e) && strlen(s + n) > 1) return 0;
        sin_final(e, "mt"); if (!strcmp(e, "mt") || !strcmp(e, "regular") || !strcmp(e, "roman") || !strcmp(e, "normal")) e[0] = 0;
        const size_t k = strlen(e); if (k >= 7 && !strcmp(e + k - 7, "oblique")) memcpy(e + k - 7, "italic", 7);
    }
    if (strlen(r) + strlen(e) >= NOMBRE) return 0;
    strcat(r, e); return 1;
}
static int busca(const char *dir, const char *cl, char *ruta, size_t nr) {
    DIR *d = opendir(dir); int hay = 0; if (!d) return 0;
    for (const struct dirent *f; !hay && (f = readdir(d)); ) {
        char r[NOMBRE]; const char *p = strrchr(f->d_name, '.');
        if (!p || (strcmp(p, ".ttf") && strcmp(p, ".otf")) || !limpia(f->d_name, (size_t)(p - f->d_name), r) || strcmp(r, cl)) continue;
        const int n = snprintf(ruta, nr, "%s/%s", dir, f->d_name); hay = n > 0 && (size_t)n < nr;
    }
    closedir(d); return hay;
}
static fz_font *carga(fz_context *ctx, const char *nombre, int negrita, int cursiva, int exacta) {
    static const char *const DIRS[] = {
#ifdef __APPLE__
        "/System/Library/Fonts/Supplemental", "/Library/Fonts",
#endif
        NULL};
    char cl[NOMBRE], ruta[4096]; (void)negrita; (void)cursiva;
    if (exacta || !clave(nombre, cl)) return NULL;         // exacta: es de las 14, y las de MuPDF tienen sus medidas
    const char *e = getenv("MOTOR_FUENTES"); int hay = 0;  // otra carpeta: para las pruebas
    if (e) hay = busca(e, cl, ruta, sizeof ruta); else for (int i = 0; !hay && DIRS[i]; i++) hay = busca(DIRS[i], cl, ruta, sizeof ruta);
    if (!hay) return NULL;
    cronica("fuente del sistema: %s", ruta);
    return fz_new_font_from_file(ctx, nombre, ruta, 0, 1);
}
void fuentes_del_sistema(fz_context *ctx) { fz_install_load_system_font_funcs(ctx, carga, NULL, NULL); }
