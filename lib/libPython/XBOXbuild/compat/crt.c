/* Compatibility with the 32-bit MSVCR71 ABI used by the Xodi CPython build.
 * Keep this file independent of the Windows headers. All functions use cdecl. */
typedef unsigned short wchar_t;
typedef unsigned int size_t;
typedef struct {
    int sec, min, hour, mday, mon, year, wday, yday, isdst;
} tm;
_Static_assert(sizeof(void *) == 4 && sizeof(long) == 4 && sizeof(tm) == 36,
               "expected VC7 x86 data layout");

enum { EINVAL = 22, ERANGE = 34, ENOSYS = 40 };
extern int *_errno(void);
static int fail(int code)
{
    *_errno() = code;
    return code;
}

/* VC7's 32-bit FILE is 32 bytes. Access data through the CRT import table. */
extern __declspec(dllimport) char _iob[];
extern __declspec(dllimport) int _sys_nerr;
extern __declspec(dllimport) char *_sys_errlist[];
extern __declspec(dllimport) long _timezone;
extern __declspec(dllimport) int _daylight;
void *__acrt_iob_func(unsigned i)
{
    return _iob + 32 * i;
}
int *__sys_nerr(void)
{
    return &_sys_nerr;
}
char **__sys_errlist(void)
{
    return _sys_errlist;
}
long *__timezone(void)
{
    return &_timezone;
}
int *__daylight(void)
{
    return &_daylight;
}

/* VC7 abort() prints a diagnostic. It has no configurable WER/report flags.
 * faulthandler's intentional crash helpers only request this as best effort. */
unsigned _set_abort_behavior(unsigned flags, unsigned mask)
{
    const unsigned previous = 1; /* _WRITE_ABORT_MSG */
    if ((previous ^ flags) & mask)
        fail(ENOSYS);
    return previous;
}

size_t wcsnlen(const wchar_t *s, size_t limit)
{
    size_t i = 0;
    while (i < limit && s[i])
        ++i;
    return i;
}

/* Keep the original buffer pointer so append errors clear the whole string. */
static int copy_wide(wchar_t *dst, size_t capacity, size_t pos, const wchar_t *src)
{
    if (!dst || !capacity)
        return fail(EINVAL);
    if (!src || pos >= capacity) {
        dst[0] = 0;
        return fail(EINVAL);
    }
    while (*src) {
        if (pos == capacity - 1) {
            dst[0] = 0;
            return fail(ERANGE);
        }
        dst[pos++] = *src++;
    }
    dst[pos] = 0;
    return 0;
}

int wcscpy_s(wchar_t *dst, size_t capacity, const wchar_t *src)
{
    return copy_wide(dst, capacity, 0, src);
}

int wcscat_s(wchar_t *dst, size_t capacity, const wchar_t *src)
{
    size_t pos = dst ? wcsnlen(dst, capacity) : 0;
    return copy_wide(dst, capacity, pos, src);
}

static int delimiter(wchar_t ch, const wchar_t *seps)
{
    for (; *seps; ++seps)
        if (ch == *seps)
            return 1;
    return 0;
}

wchar_t *wcstok_s(wchar_t *s, const wchar_t *seps, wchar_t **context)
{
    if (!seps || !context || (!s && !*context)) {
        fail(EINVAL);
        return 0;
    }
    if (!s)
        s = *context;
    while (*s && delimiter(*s, seps))
        ++s;
    wchar_t *start = s;
    while (*s && !delimiter(*s, seps))
        ++s;
    if (*s)
        *s++ = 0;
    *context = s;
    return s == start ? 0 : start;
}

extern tm *localtime(const long *);
extern tm *gmtime(const long *);
static int convert_time(tm *out, const long *time, tm *(*convert)(const long *))
{
    if (!out)
        return fail(EINVAL);
    __builtin_memset(out, 0xff, sizeof(*out));
    if (!time || *time < 0)
        return fail(EINVAL);
    tm *value = convert(time);
    if (!value)
        return fail(EINVAL);
    *out = *value;
    return 0;
}
int _localtime32_s(tm *out, const long *time)
{
    return convert_time(out, time, localtime);
}
int _gmtime32_s(tm *out, const long *time)
{
    return convert_time(out, time, gmtime);
}
