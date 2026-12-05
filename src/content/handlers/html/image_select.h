/*
 * This file is part of TinyFox, https://github.com/xyproto/tinyfox
 * Licensed under the MIT License.
 */

#ifndef TINYFOX_HTML_IMAGE_SELECT_H
#define TINYFOX_HTML_IMAGE_SELECT_H

#include <stdbool.h>
#include <stddef.h>
#include <libcss/select.h>

struct html_image_candidate {
	const char *url;
	size_t length;
	double density;
};

bool html_image_srcset_select(const char *srcset,
			      double source_size,
			      double density,
			      const char *fallback,
			      struct html_image_candidate *candidate);

css_error html_image_source_size(const char *sizes,
				 css_select_ctx *ctx,
				 const css_unit_ctx *units,
				 const css_media *media,
				 double auto_size,
				 double *size);

#endif
