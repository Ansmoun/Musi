/* cover.c - portadas embebidas sin dependencias externas.
 *
 * Formatos soportados:
 *  - M4A/MP4: atomo moov.udta.meta.ilst.covr.data (payload JPEG/PNG)
 *  - MP3: ID3v2.2/2.3/2.4 frame APIC/PIC
 *  - FLAC: bloque de metadatos PICTURE (tipo 6)
 * La imagen extraida se cachea en <cache>/covers/<hash>.<ext> para no
 * volver a parsear el archivo.
 */
#include "cover.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>
#include <unistd.h>
#include <time.h>

static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static uint32_t rd24(const uint8_t *p) { return (uint32_t)p[0] << 16 | p[1] << 8 | p[2]; }

static uint32_t id3_synchsafe(const uint8_t *p)
{
    return (uint32_t)(p[0] & 0x7F) << 21 | (p[1] & 0x7F) << 14 | (p[2] & 0x7F) << 7 | (p[3] & 0x7F);
}

/* ------------------------------ MP4/M4A ------------------------------ */

/* busca el primer atomo de tipo type en [b, len); devuelve el payload (tras
 * la cabecera) y, si out_size no es NULL, el tamaño del atomo completo */
static const uint8_t *mp4_child(const uint8_t *b, size_t len, const char *type,
                                int skip, size_t *out_size)
{
    size_t off = (size_t)skip;
    while (off + 8 <= len) {
        uint64_t size = rd32(b + off);
        size_t hdr = 8;
        if (size == 1) {
            if (off + 16 > len) return NULL;
            size = (uint64_t)rd32(b + off + 8) << 32 | rd32(b + off + 12);
            hdr = 16;
        } else if (size == 0) {
            size = len - off;
        }
        if (size < hdr || off + size > len) return NULL;
        if (memcmp(b + off + 4, type, 4) == 0) {
            if (out_size) *out_size = (size_t)size;
            return b + off + hdr;
        }
        off += (size_t)size;
    }
    return NULL;
}

static const uint8_t *mp4_find(const uint8_t *b, size_t len, const char *path)
{
    /* path: "moov.udta.meta.ilst" etc.; meta lleva 4 bytes de version/flags */
    const char *dot = strchr(path, '.');
    const uint8_t *child = mp4_child(b, len, path, 0, NULL);
    if (!child) return NULL;
    if (!dot) return child;
    int skip = memcmp(path, "meta", 4) == 0 ? 4 : 0;
    /* remaining: bytes reales hasta el fin del buffer; si el salto de meta no
     * cabe, el underflow daria una longitud enorme y un over-read de heap */
    size_t remaining = len - (size_t)(child - b);
    if ((size_t)skip >= remaining) return NULL;
    const char *rest = dot + 1;
    return mp4_find(child + skip, remaining - (size_t)skip, rest);
}

static const uint8_t *m4a_cover(const uint8_t *b, size_t len, size_t *out_len)
{
    const uint8_t *ilst = mp4_find(b, len, "moov.udta.meta.ilst");
    if (!ilst) return NULL;
    size_t off = 0;
    size_t ilst_len = len - (size_t)(ilst - b);
    while (off + 8 <= ilst_len) {
        uint32_t size = rd32(ilst + off);
        if (size < 8 || off + size > ilst_len) break;
        if (memcmp(ilst + off + 4, "covr", 4) == 0) {
            size_t dsize = 0;
            const uint8_t *data = mp4_child(ilst + off + 8, size - 8, "data", 0, &dsize);
            if (data && dsize >= 16) {
                /* data: 4B version/flags + 4B locale + payload */
                size_t plen = dsize - 16;
                if (plen > 16 && data + 8 + plen <= b + len) {
                    *out_len = plen;
                    return data + 8;
                }
            }
        }
        off += size;
    }
    return NULL;
}

/* ------------------------------ MP3 ID3v2 ------------------------------ */

static const uint8_t *id3_cover(const uint8_t *b, size_t len, size_t *out_len)
{
    if (len < 10 || memcmp(b, "ID3", 3) != 0) return NULL;
    int ver = b[3];
    size_t tag_size = id3_synchsafe(b + 6);
    if (tag_size + 10 > len) tag_size = len - 10;
    const uint8_t *p = b + 10;
    const uint8_t *end = b + 10 + tag_size;

    if (ver == 2) {
        while (p + 6 <= end) {
            uint32_t fsz = rd24(p + 3);
            if (fsz == 0 || p + 6 + fsz > end) break;
            if (memcmp(p, "PIC", 3) == 0) {
                const uint8_t *fe = p + 6 + fsz;      /* fin del frame */
                if (p + 6 + 3 + 1 + 1 > fe) break;
                const uint8_t *d = p + 6 + 3 + 1;     /* encoding(1)+formato(3) despues; aqui empieza tipo */
                d += 1;                               /* tipo(1) */
                const uint8_t *desc = d;
                while (desc < fe && *desc) desc++;    /* descripcion latin1 */
                if (desc + 1 < fe) {
                    *out_len = (size_t)(fe - (desc + 1));
                    return desc + 1;
                }
            }
            p += 6 + fsz;
        }
        return NULL;
    }

    while (p + 10 <= end) {
        uint32_t fsz = ver >= 4 ? id3_synchsafe(p + 4) : rd32(p + 4);
        if (fsz == 0 || p + 10 + fsz > end) break;
        if (memcmp(p, "APIC", 4) == 0) {
            const uint8_t *d = p + 10;
            const uint8_t *de = d + fsz;
            int enc = d[0];
            const uint8_t *mime = d + 1;
            while (mime < de && *mime) mime++;      /* mime latin1 */
            if (mime + 1 >= de) break;
            mime++;                                  /* null */
            const uint8_t *desc = mime + 1;          /* tipo de imagen (1B) */
            if (enc == 1 || enc == 2) {              /* UTF-16: doble null */
                while (desc + 1 < de && (desc[0] || desc[1])) desc += 2;
                desc += 2;
            } else {
                while (desc < de && *desc) desc++;
                desc++;
            }
            if (desc < de) {
                *out_len = (size_t)(de - desc);
                return desc;
            }
        }
        p += 10 + fsz;
    }
    return NULL;
}

/* ------------------------------ FLAC ------------------------------ */

static const uint8_t *flac_cover(const uint8_t *b, size_t len, size_t *out_len)
{
    if (len < 8 || memcmp(b, "fLaC", 4) != 0) return NULL;
    size_t off = 4;
    while (off + 4 <= len) {
        int last = b[off] & 0x80;
        int type = b[off] & 0x7F;
        uint32_t blen = rd24(b + off + 1);
        off += 4;
        if (off + blen > len) break;
        if (type == 6 && blen > 32) { /* PICTURE */
            const uint8_t *d = b + off;
            uint32_t mime_len = rd32(d + 4);
            size_t q = 8 + mime_len;
            if (q + 4 > blen) break;
            uint32_t desc_len = rd32(d + q);
            q += 4 + desc_len + 16; /* desc + w,h,depth,colors */
            if (q + 4 > blen) break;
            uint32_t dlen = rd32(d + q);
            q += 4;
            if (q + dlen <= blen && dlen > 32) {
                *out_len = dlen;
                return d + q;
            }
        }
        off += blen;
        if (last) break;
    }
    return NULL;
}

/* ------------------------------ cache ------------------------------ */

/* base del cache (<dir>/<hash>) sin leer el archivo: barata de calcular
 * cada frame; la extension real depende del formato de la imagen embebida */
bool cover_cache_base(const char *song_path, char *out, size_t out_cap)
{
    out[0] = 0;
    if (!song_path) return false;
    struct stat st;
    if (stat(song_path, &st) != 0) return false;

    char *cache = user_cache_dir();
    if (!cache) return false;
    char dir[600];
    snprintf(dir, sizeof(dir), "%s/covers", cache);
    free(cache);
    /* mkdir nativo: system() no es fiable en el sandbox de Android */
    util_mkdir_p(dir);

    char key[700];
    snprintf(key, sizeof(key), "%s|%llu", song_path,
             (unsigned long long)st.st_size);
    snprintf(out, out_cap, "%s/%016llx", dir, fnv1a(key));
    return true;
}

bool cover_extract_to_cache(const char *song_path, char *out_path, size_t out_cap)
{
    out_path[0] = 0;
    if (!song_path) return false;

    char base[600];
    if (!cover_cache_base(song_path, base, sizeof(base))) return false;

    FILE *f = fopen(song_path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (fsize < 64 || fsize > 256 * 1024 * 1024) { fclose(f); return false; }
    uint8_t *buf = malloc((size_t)fsize);
    if (!buf) { fclose(f); return false; }
    /* lectura por bloques con cesiones: en equipos de 2 nucleos, leer un
     * archivo grande de una vez roba CPU al hilo de audio y traba el menu */
    {
        long done = 0;
        const long chunk = 256 * 1024;
        while (done < fsize) {
            long want = fsize - done > chunk ? chunk : fsize - done;
            if (fread(buf + done, 1, (size_t)want, f) != (size_t)want) {
                free(buf);
                fclose(f);
                return false;
            }
            done += want;
            struct timespec ts = { 0, 2 * 1000 * 1000 };
            nanosleep(&ts, NULL);
        }
    }
    fclose(f);

    size_t clen = 0;
    const uint8_t *img = NULL;
    if (memcmp(buf, "ID3", 3) == 0)            img = id3_cover(buf, (size_t)fsize, &clen);
    else if (memcmp(buf, "fLaC", 4) == 0)      img = flac_cover(buf, (size_t)fsize, &clen);
    else                                       img = m4a_cover(buf, (size_t)fsize, &clen);
    if (!img) { free(buf); return false; }

    /* solo aceptamos JPEG o PNG con firma valida; si no, no cacheamos nada */
    const char *ext = NULL;
    if (clen > 4 && img[0] == 0xFF && img[1] == 0xD8 && img[2] == 0xFF) ext = ".jpg";
    else if (clen > 8 && img[0] == 0x89 && img[1] == 'P' && img[2] == 'N' && img[3] == 'G') ext = ".png";
    if (!ext) { free(buf); return false; }

    snprintf(out_path, out_cap, "%s%s", base, ext);
    /* si ya existe (de una extraccion previa), no reescribimos */
    if (access(out_path, F_OK) != 0) {
        char tmp[700];
        snprintf(tmp, sizeof(tmp), "%s.tmp%d", out_path, (int)getpid());
        FILE *o = fopen(tmp, "wb");
        if (!o) { free(buf); out_path[0] = 0; return false; }
        fwrite(img, 1, clen, o);
        fclose(o);
        rename(tmp, out_path);   /* atomico: nunca queda un jpg a medias */
    }
    free(buf);
    return true;
}
