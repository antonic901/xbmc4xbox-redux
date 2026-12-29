/* CPython Win32 path helpers for Xbox. UTF-16 drive paths and ordinary
   UNC shares only. No DOS device namespaces or extended-length prefixes. */
#include <stddef.h>
#ifdef _WIN32
#define CALL __stdcall
#else
#define CALL
#endif
typedef const wchar_t *Path;
#define INVALID ((int)0x80070057u)
#define TOO_SMALL ((int)0x8007007au)

static int slash(wchar_t c)
{
    return c == L'\\' || c == L'/';
}
static int drive(Path p)
{
    return ((p[0] >= 'A' && p[0] <= 'Z') || (p[0] >= 'a' && p[0] <= 'z')) && p[1] == ':';
}

static Path root_end(Path p)
{
    if (drive(p))
        return p + 2 + slash(p[2]);
    if (!slash(*p))
        return p;
    if (!slash(p[1]))
        return p + 1;
    p += 2;
    for (int i = 0; i < 2; ++i) {
        while (*p && !slash(*p))
            ++p;
        if (*p)
            ++p;
    }
    return p;
}

static int CALL skip_root(Path p, Path *tail)
{
    if (!tail)
        return INVALID;
    *tail = NULL;
    if (!p)
        return INVALID;
    Path end = root_end(p);
    if (end == p)
        return INVALID;
    *tail = end;
    return 0;
}

/* _Py_add_relfile calls this with out == base. Read each component before
   appending it, and never move it to the right when normalizing in place. */
static int CALL combine(wchar_t *out, size_t cap, Path base, Path more, unsigned flags)
{
    if (!out || !cap || cap > 32768 || (!base && !more) || (flags & ~1u))
        return INVALID;
    if (!base)
        base = L"";
    if (!more)
        more = L"";
    if (drive(more) || (slash(more[0]) && slash(more[1])) || !*base) {
        base = more;
        more = L"";
    }
    if (out == more && *more)
        return INVALID;
    Path end = root_end(base);
    int anchored = end > base && slash(end[-1]);
    int unc = slash(*base) && slash(base[1]);
    size_t n = 0;
#define PUT(c)            \
    do {                  \
        if (n >= cap - 1) \
            goto small;   \
        out[n++] = (c);   \
    } while (0)
    while (base != end) {
        PUT(slash(*base) ? L'\\' : *base);
        ++base;
    }
    if (slash(*more)) {
        base = L"";
        if (!anchored)
            PUT(L'\\');
        anchored = 1;
    }
    size_t floor = n;
    for (int i = 0; i < 2; ++i) {
        Path p = i ? more : base;
        while (*p) {
            if (slash(*p)) {
                ++p;
                continue;
            }
            Path part = p;
            while (*p && !slash(*p))
                ++p;
            if (p - part == 1 && *part == '.')
                continue;
            int parent = p - part == 2 && part[0] == '.' && part[1] == '.';
            if (parent && n > floor) {
                while (n > floor && !slash(out[n - 1]))
                    --n;
                if (n > floor)
                    --n;
                continue;
            }
            if (parent && (anchored || unc))
                continue;
            if (n && !slash(out[n - 1]) && !(n == 2 && out[1] == ':'))
                PUT(L'\\');
            while (part != p) {
                PUT(*part);
                ++part;
            }
            if (parent)
                floor = n;
        }
    }
    if (!n)
        PUT(L'.');
    out[n] = 0;
    return 0;
small:
    out[0] = 0;
    return TOO_SMALL;
#undef PUT
}

#ifdef _WIN32
__typeof__(&skip_root) imp_skip __asm__("__imp__PathCchSkipRoot@8") = skip_root;
__typeof__(&combine) imp_combine __asm__("__imp__PathCchCombineEx@20") = combine;
#endif
