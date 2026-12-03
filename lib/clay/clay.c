#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wunused-variable"
#define CLAY_IMPLEMENTATION
#include "clay.h"
#pragma GCC diagnostic pop

const int32_t *
clay_open_elements(int32_t *n)
{
	Clay_Context *context = Clay_GetCurrentContext();

	*n = context->openLayoutElementStack.length;
	return context->openLayoutElementStack.internalArray;
}

uint32_t
clay_open_clip(void)
{
	Clay_Context *context = Clay_GetCurrentContext();
	Clay_LayoutElement *e;

	for (int32_t i = context->openLayoutElementStack.length - 2; i >= 0; i--) {
		e = Clay_LayoutElementArray_Get(&context->layoutElements, context->openLayoutElementStack.internalArray[i]);
		if (e->config.clip.horizontal || e->config.clip.vertical)
			return e->id;
	}
	return 0;
}
