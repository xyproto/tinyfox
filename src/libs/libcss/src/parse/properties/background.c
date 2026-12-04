/*
 * This file is part of LibCSS.
 * Licensed under the MIT License,
 *		  http://www.opensource.org/licenses/mit-license.php
 * Copyright 2009 John-Mark Bell <jmb@netsurf-browser.org>
 */

#include <assert.h>
#include <string.h>
#include <strings.h>

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "parse/properties/properties.h"
#include "parse/properties/utils.h"

css_error css__parse_background_size(css_language *c,
				     const parserutils_vector *vector,
				     int32_t *ctx,
				     css_style *result)
{
	int32_t orig_ctx = *ctx;
	const css_token *token = parserutils_vector_peek(vector, *ctx);
	css_fixed length[2] = {-1, -1};
	uint32_t unit[2] = {UNIT_PX, UNIT_PX};
	css_error error;
	enum flag_value flag;
	unsigned i;

	if (token == NULL)
		return CSS_INVALID;
	flag = get_css_flag_value(c, token);
	if (flag != FLAG_VALUE__NONE) {
		parserutils_vector_iterate(vector, ctx);
		return css_stylesheet_style_flag_value(
			result, flag, CSS_PROP_BACKGROUND_SIZE);
	}
	if (token->type == CSS_TOKEN_IDENT) {
		const char *name = lwc_string_data(token->idata);
		size_t len = lwc_string_length(token->idata);
		if ((len == 5 && strncasecmp(name, "cover", 5) == 0) ||
		    (len == 7 && strncasecmp(name, "contain", 7) == 0)) {
			parserutils_vector_iterate(vector, ctx);
			return css__stylesheet_style_appendOPV(
				result,
				CSS_PROP_BACKGROUND_SIZE,
				0,
				len == 5 ? BACKGROUND_SIZE_COVER
					 : BACKGROUND_SIZE_CONTAIN);
		}
	}
	for (i = 0; i < 2; i++) {
		bool match = false;
		token = parserutils_vector_peek(vector, *ctx);
		if (token != NULL && token->type == CSS_TOKEN_IDENT)
			lwc_string_caseless_isequal(token->idata,
						    c->strings[AUTO],
						    &match);
		if (match) {
			parserutils_vector_iterate(vector, ctx);
		} else {
			error = css__parse_unit_specifier(
				c, vector, ctx, UNIT_PX, &length[i], &unit[i]);
			if (error == CSS_INVALID && i == 1) {
				length[i] = -1;
				unit[i] = UNIT_PX;
				break;
			}
			if (error != CSS_OK)
				goto invalid;
			if (length[i] < 0 ||
			    (unit[i] != UNIT_PCT && !(unit[i] & UNIT_LENGTH))) {
				error = CSS_INVALID;
				goto invalid;
			}
		}
		consumeWhitespace(vector, ctx);
	}
	error = css__stylesheet_style_appendOPV(
		result, CSS_PROP_BACKGROUND_SIZE, 0, BACKGROUND_SIZE_SET);
	if (error == CSS_OK)
		error = css__stylesheet_style_vappend(
			result, 4, length[0], unit[0], length[1], unit[1]);
	if (error == CSS_OK)
		return CSS_OK;
invalid:
	*ctx = orig_ctx;
	return error;
}

/* Fully transparent underlays can be omitted by the single-image renderer.
 * Reject other gradients rather than silently discarding visible layers. */
static css_error parse_transparent_gradient(css_language *c,
					    const parserutils_vector *vector,
					    int32_t *ctx)
{
	const css_token *token = parserutils_vector_iterate(vector, ctx);
	unsigned stops = 0;

	if (token == NULL || token->type != CSS_TOKEN_FUNCTION ||
	    lwc_string_length(token->idata) != 15 ||
	    strncasecmp(lwc_string_data(token->idata), "linear-gradient", 15) !=
		    0)
		return CSS_INVALID;

	do {
		uint16_t value;
		uint32_t colour;
		css_error error = css__parse_colour_specifier(
			c, vector, ctx, &value, &colour);
		if (error != CSS_OK)
			return error;
		if (value == COLOR_CURRENT_COLOR || (colour >> 24) != 0)
			return CSS_INVALID;
		stops++;
		consumeWhitespace(vector, ctx);
		token = parserutils_vector_iterate(vector, ctx);
	} while (tokenIsChar(token, ','));

	return tokenIsChar(token, ')') && stops >= 2 ? CSS_OK : CSS_INVALID;
}

css_error css__parse_background_image_layers(css_language *c,
					     const parserutils_vector *vector,
					     int32_t *ctx,
					     css_style *result)
{
	int32_t orig_ctx = *ctx;
	const css_token *token = parserutils_vector_peek(vector, *ctx);
	enum flag_value flag = token != NULL ? get_css_flag_value(c, token)
					     : FLAG_VALUE__NONE;
	css_error error = css__parse_background_image(c, vector, ctx, result);

	if (error != CSS_OK || flag != FLAG_VALUE__NONE)
		return error;
	consumeWhitespace(vector, ctx);
	while (tokenIsChar(parserutils_vector_peek(vector, *ctx), ',')) {
		parserutils_vector_iterate(vector, ctx);
		consumeWhitespace(vector, ctx);
		error = parse_transparent_gradient(c, vector, ctx);
		if (error != CSS_OK) {
			*ctx = orig_ctx;
			return error;
		}
		consumeWhitespace(vector, ctx);
	}
	return CSS_OK;
}

static css_error parse_transparent_underlays(css_language *c,
					     const parserutils_vector *vector,
					     int32_t *ctx,
					     css_style *color_style,
					     bool *color)
{
	const css_prop_handler parsers[] = {css__parse_background_attachment,
					    css__parse_background_position,
					    css__parse_background_repeat};
	const css_token *token;
	css_style *ignored;
	css_error error = css__stylesheet_style_create(c->sheet, &ignored);
	if (error != CSS_OK)
		return error;

	while (tokenIsChar(parserutils_vector_peek(vector, *ctx), ',')) {
		bool seen[3] = {false, false, false};

		/* A background colour is only allowed on the last layer. */
		if (!*color) {
			error = CSS_INVALID;
			break;
		}
		parserutils_vector_iterate(vector, ctx);
		consumeWhitespace(vector, ctx);
		error = parse_transparent_gradient(c, vector, ctx);
		if (error != CSS_OK)
			break;
		consumeWhitespace(vector, ctx);

		while ((token = parserutils_vector_peek(vector, *ctx)) !=
			       NULL &&
		       !tokenIsChar(token, ',') && !tokenIsChar(token, '!')) {
			size_t i;
			for (i = 0; i < sizeof(parsers) / sizeof(parsers[0]);
			     i++) {
				if (seen[i])
					continue;
				error = parsers[i](c, vector, ctx, ignored);
				if (error == CSS_OK) {
					seen[i] = true;
					break;
				}
				if (error != CSS_INVALID)
					goto cleanup;
			}
			if (i == sizeof(parsers) / sizeof(parsers[0])) {
				if (!*color) {
					error = CSS_INVALID;
					goto cleanup;
				}
				error = css__parse_background_color(
					c, vector, ctx, color_style);
				if (error != CSS_OK)
					goto cleanup;
				*color = false;
			}
			consumeWhitespace(vector, ctx);
		}
	}

cleanup:
	css__stylesheet_style_destroy(ignored);
	return error;
}

/**
 * Parse background
 *
 * \param c	  Parsing context
 * \param vector  Vector of tokens to process
 * \param ctx	  Pointer to vector iteration context
 * \param result  Pointer to location to receive resulting style
 * \return CSS_OK on success,
 *	   CSS_NOMEM on memory exhaustion,
 *	   CSS_INVALID if the input is not valid
 *
 * Post condition: \a *ctx is updated with the next token to process
 *		   If the input is invalid, then \a *ctx remains unchanged.
 */
css_error css__parse_background(css_language *c,
				const parserutils_vector *vector,
				int32_t *ctx,
				css_style *result)
{
	int32_t orig_ctx = *ctx;
	int prev_ctx;
	const css_token *token;
	css_error error = CSS_OK;
	bool attachment = true;
	bool color = true;
	bool image = true;
	bool position = true;
	bool repeat = true;
	bool size = true;
	css_style *attachment_style;
	css_style *color_style;
	css_style *image_style;
	css_style *position_style;
	css_style *repeat_style;
	enum flag_value flag_value;

	/* Firstly, handle inherit */
	token = parserutils_vector_peek(vector, *ctx);
	if (token == NULL)
		return CSS_INVALID;

	flag_value = get_css_flag_value(c, token);

	if (flag_value != FLAG_VALUE__NONE) {
		error = css_stylesheet_style_flag_value(
			result, flag_value, CSS_PROP_BACKGROUND_ATTACHMENT);
		if (error != CSS_OK)
			return error;

		error = css_stylesheet_style_flag_value(
			result, flag_value, CSS_PROP_BACKGROUND_COLOR);
		if (error != CSS_OK)
			return error;

		error = css_stylesheet_style_flag_value(
			result, flag_value, CSS_PROP_BACKGROUND_IMAGE);
		if (error != CSS_OK)
			return error;

		error = css_stylesheet_style_flag_value(
			result, flag_value, CSS_PROP_BACKGROUND_POSITION);
		if (error != CSS_OK)
			return error;

		error = css_stylesheet_style_flag_value(
			result, flag_value, CSS_PROP_BACKGROUND_REPEAT);
		if (error != CSS_OK)
			return error;
		error = css_stylesheet_style_flag_value(
			result, flag_value, CSS_PROP_BACKGROUND_SIZE);
		if (error == CSS_OK)
			parserutils_vector_iterate(vector, ctx);

		return error;
	}

	/* allocate styles */
	error = css__stylesheet_style_create(c->sheet, &attachment_style);
	if (error != CSS_OK)
		return error;

	error = css__stylesheet_style_create(c->sheet, &color_style);
	if (error != CSS_OK) {
		css__stylesheet_style_destroy(attachment_style);
		return error;
	}

	error = css__stylesheet_style_create(c->sheet, &image_style);
	if (error != CSS_OK) {
		css__stylesheet_style_destroy(attachment_style);
		css__stylesheet_style_destroy(color_style);
		return error;
	}

	error = css__stylesheet_style_create(c->sheet, &position_style);
	if (error != CSS_OK) {
		css__stylesheet_style_destroy(attachment_style);
		css__stylesheet_style_destroy(color_style);
		css__stylesheet_style_destroy(image_style);
		return error;
	}

	error = css__stylesheet_style_create(c->sheet, &repeat_style);
	if (error != CSS_OK) {
		css__stylesheet_style_destroy(attachment_style);
		css__stylesheet_style_destroy(color_style);
		css__stylesheet_style_destroy(image_style);
		css__stylesheet_style_destroy(position_style);
		return error;
	}

	/* Attempt to parse the various longhand properties */
	do {
		prev_ctx = *ctx;
		error = CSS_OK;

		if (is_css_inherit(c, token)) {
			error = CSS_INVALID;
			goto css__parse_background_cleanup;
		}

		/* Try each property parser in turn, but only if we
		 * haven't already got a value for this property.
		 */
		if (!position && size && tokenIsChar(token, '/')) {
			parserutils_vector_iterate(vector, ctx);
			consumeWhitespace(vector, ctx);
			token = parserutils_vector_peek(vector, *ctx);
			if (token == NULL ||
			    get_css_flag_value(c, token) != FLAG_VALUE__NONE) {
				error = CSS_INVALID;
				goto css__parse_background_cleanup;
			}
			error = css__parse_background_size(
				c, vector, ctx, result);
			if (error != CSS_OK)
				goto css__parse_background_cleanup;
			size = false;
		} else if ((attachment) &&
			   (error = css__parse_background_attachment(
				    c, vector, ctx, attachment_style)) ==
				   CSS_OK) {
			attachment = false;
		} else if ((color) &&
			   (error = css__parse_background_color(
				    c, vector, ctx, color_style)) == CSS_OK) {
			color = false;
		} else if ((image) &&
			   (error = css__parse_background_image(
				    c, vector, ctx, image_style)) == CSS_OK) {
			image = false;
		} else if ((position) &&
			   (error = css__parse_background_position(
				    c, vector, ctx, position_style)) ==
				   CSS_OK) {
			position = false;
		} else if ((repeat) &&
			   (error = css__parse_background_repeat(
				    c, vector, ctx, repeat_style)) == CSS_OK) {
			repeat = false;
		}

		if (error == CSS_OK) {
			consumeWhitespace(vector, ctx);

			token = parserutils_vector_peek(vector, *ctx);
		} else {
			/* Forcibly cause loop to exit */
			token = NULL;
		}
	} while (*ctx != prev_ctx && token != NULL);

	token = parserutils_vector_peek(vector, *ctx);
	if (tokenIsChar(token, ',')) {
		error = parse_transparent_underlays(
			c, vector, ctx, color_style, &color);
		if (error != CSS_OK)
			goto css__parse_background_cleanup;
	}

	if (attachment) {
		error = css__stylesheet_style_appendOPV(
			attachment_style,
			CSS_PROP_BACKGROUND_ATTACHMENT,
			0,
			BACKGROUND_ATTACHMENT_SCROLL);
		if (error != CSS_OK)
			goto css__parse_background_cleanup;
	}

	if (color) {
		error = css__stylesheet_style_appendOPV(
			color_style,
			CSS_PROP_BACKGROUND_COLOR,
			0,
			BACKGROUND_COLOR_TRANSPARENT);
		if (error != CSS_OK)
			goto css__parse_background_cleanup;
	}

	if (image) {
		error = css__stylesheet_style_appendOPV(
			image_style,
			CSS_PROP_BACKGROUND_IMAGE,
			0,
			BACKGROUND_IMAGE_NONE);
		if (error != CSS_OK)
			goto css__parse_background_cleanup;
	}

	if (position) {
		error = css__stylesheet_style_appendOPV(
			position_style,
			CSS_PROP_BACKGROUND_POSITION,
			0,
			BACKGROUND_POSITION_HORZ_LEFT |
				BACKGROUND_POSITION_VERT_TOP);
		if (error != CSS_OK)
			goto css__parse_background_cleanup;
	}

	if (repeat) {
		error = css__stylesheet_style_appendOPV(
			repeat_style,
			CSS_PROP_BACKGROUND_REPEAT,
			0,
			BACKGROUND_REPEAT_REPEAT);
		if (error != CSS_OK)
			goto css__parse_background_cleanup;
	}

	if (size) {
		error = css__stylesheet_style_appendOPV(
			result,
			CSS_PROP_BACKGROUND_SIZE,
			0,
			BACKGROUND_SIZE_SET);
		if (error == CSS_OK)
			error = css__stylesheet_style_vappend(
				result, 4, -1, UNIT_PX, -1, UNIT_PX);
		if (error != CSS_OK)
			goto css__parse_background_cleanup;
	}

	error = css__stylesheet_merge_style(result, attachment_style);
	if (error != CSS_OK)
		goto css__parse_background_cleanup;

	error = css__stylesheet_merge_style(result, color_style);
	if (error != CSS_OK)
		goto css__parse_background_cleanup;

	error = css__stylesheet_merge_style(result, image_style);
	if (error != CSS_OK)
		goto css__parse_background_cleanup;

	error = css__stylesheet_merge_style(result, position_style);
	if (error != CSS_OK)
		goto css__parse_background_cleanup;

	error = css__stylesheet_merge_style(result, repeat_style);

css__parse_background_cleanup:
	css__stylesheet_style_destroy(attachment_style);
	css__stylesheet_style_destroy(color_style);
	css__stylesheet_style_destroy(image_style);
	css__stylesheet_style_destroy(position_style);
	css__stylesheet_style_destroy(repeat_style);

	if (error != CSS_OK)
		*ctx = orig_ctx;

	return error;
}
