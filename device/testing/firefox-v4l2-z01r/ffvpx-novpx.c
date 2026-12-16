/* SPDX-License-Identifier: MIT */
/* Stands in for Firefox's bundled libmozavcodec.so: same library, minus the
 * VP8/VP9 decoders, so Firefox hands those to the FFmpeg in LD_LIBRARY_PATH
 * (V4L2 hardware decoding, with FFmpeg's own software decoder as fallback). */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stddef.h>

#define REAL "/usr/lib/firefox/libmozavcodec.so"
#define ID_VP8 139
#define ID_VP9 166

/* public, stable head of struct AVCodec */
struct codec { const char *name, *long_name; int type, id; };

static void *real(const char *sym)
{
	static void *h;
	if (!h)
		h = dlopen(REAL, RTLD_NOW | RTLD_LOCAL);
	return h ? dlsym(h, sym) : NULL;
}

static void *f_iterate, *f_is_decoder, *f_find, *f_find_name;

/* resolve before the sandbox closes */
__attribute__((constructor)) static void init(void)
{
	f_iterate = real("av_codec_iterate");
	f_is_decoder = real("av_codec_is_decoder");
	f_find = real("avcodec_find_decoder");
	f_find_name = real("avcodec_find_decoder_by_name");
}

static int hidden(const struct codec *c)
{
	return c && (c->id == ID_VP8 || c->id == ID_VP9) &&
	       ((int (*)(const void *))f_is_decoder)(c);
}

const void *av_codec_iterate(void **opaque)
{
	const void *c;
	do
		c = ((const void *(*)(void **))f_iterate)(opaque);
	while (hidden(c));
	return c;
}

const void *avcodec_find_decoder(int id)
{
	const void *c = ((const void *(*)(int))f_find)(id);
	return hidden(c) ? NULL : c;
}

const void *avcodec_find_decoder_by_name(const char *name)
{
	const void *c = ((const void *(*)(const char *))f_find_name)(name);
	return hidden(c) ? NULL : c;
}
