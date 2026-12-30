/* What the compiler may call by itself; there is no C library */
typedef unsigned int __attribute__((may_alias, aligned(1))) Long;
void *memset(void *d, int v, unsigned long n)
{
	unsigned char *p = d;
	while (n--) { *p++ = v; __asm__ volatile(""); }
	return d;
}
void *memcpy(void *d, const void *s, unsigned long n)
{
	unsigned char *p = d; const unsigned char *q = s;
	for (; n >= 16; n -= 16, p += 16, q += 16) { const Long *const a = (const Long *)q; Long *const b = (Long *)p; const unsigned w = a[0], x = a[1], y = a[2], z = a[3]; b[0] = w; b[1] = x; b[2] = y; b[3] = z; }
	while (n--) { *p++ = *q++; __asm__ volatile(""); }
	return d;
}
