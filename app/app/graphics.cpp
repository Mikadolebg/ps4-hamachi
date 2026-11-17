#define GRAPHICS_USES_FONT
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>

#include <string>

#include "graphics.h"
//#include "log.h"

Scene2D::Scene2D(int w, int h, int pixelDepth)
{
	this->width = w;
	this->height = h;
	this->depth = pixelDepth;
	
	this->frameBufferSize = this->width * this->height * this->depth;
	this->tintPercent = 0;
}

bool Scene2D::InitFreeType(void)
{
	int rc;
#ifdef GRAPHICS_USES_FONT
	// Load freetype
	rc = sceSysmoduleLoadModule(0x009A);

	if (rc < 0)
	{
		printf("Failed to load freetype: %s\n", strerror(errno));
		return false;
	}

	// Initialize freetype
	rc = FT_Init_FreeType(&this->ftLib);

	if (rc != 0)
	{
		printf("Failed to initialize freetype: %s\n", strerror(errno));
		return false;
	}
#endif
	return true;
}

bool Scene2D::Init(size_t memSize, int numFrameBuffers)
{
	int rc;
	
	this->video = sceVideoOutOpen(ORBIS_VIDEO_USER_MAIN, ORBIS_VIDEO_OUT_BUS_MAIN, 0, 0);
	this->videoMem = NULL;

	if (this->video < 0)
	{
		printf("Failed to open a video out handle: %s\n", strerror(errno));
		return false;
	}
	
	/* Each failure below releases what the previous steps acquired. */
	if(!initFlipQueue())
	{
		printf("Failed to initialize flip queue: %s\n", strerror(errno));
		sceVideoOutClose(this->video);
		return false;
	}
	
	if(!allocateVideoMem(memSize, 0x200000))
	{
		printf("Failed to allocate video memory: %s\n", strerror(errno));
		sceKernelDeleteEqueue(this->flipQueue);
		sceVideoOutClose(this->video);
		return false;
	}
	
	if(!allocateFrameBuffers(numFrameBuffers))
	{
		printf("Failed to allocate frame buffers: %s\n", strerror(errno));
		deallocateVideoMem();
		sceKernelDeleteEqueue(this->flipQueue);
		sceVideoOutClose(this->video);
		return false;
	}
	
	sceVideoOutSetFlipRate(this->video, 0);
	return true;
}

bool Scene2D::initFlipQueue()
{
	int rc = sceKernelCreateEqueue(&flipQueue, "homebrew flip queue");
	
	if(rc < 0)
		return false;
		
	/* Without the flip event, FrameWait() would block forever on an
	   untimed sceKernelWaitEqueue that can never be signalled. */
	if(sceVideoOutAddFlipEvent(flipQueue, this->video, 0) < 0)
	{
		sceKernelDeleteEqueue(flipQueue);
		return false;
	}
	return true;
}

bool Scene2D::allocateFrameBuffers(int num)
{
	// Allocate frame buffers array (value-initialized: deallocateVideoMem
	// may run on a partial allocation)
	this->frameBuffers = new char*[num]();
	
	// Set the display buffers
	for(int i = 0; i < num; i++)
		this->frameBuffers[i] = this->allocateDisplayMem(frameBufferSize);

	// Set SRGB pixel format
	sceVideoOutSetBufferAttribute(&this->attr, 0x80000000, 1, 0, this->width, this->height, this->width);
	
	// Register the buffers to the video handle
	return (sceVideoOutRegisterBuffers(this->video, 0, (void **)this->frameBuffers, num, &this->attr) == 0);
}

char *Scene2D::allocateDisplayMem(size_t size)
{
	// Essentially just bump allocation
	char *allocatedPtr = (char *)videoMemSP;
	videoMemSP += size;

	return allocatedPtr;
}

bool Scene2D::allocateVideoMem(size_t size, int alignment)
{
	int rc;
	
	// Align the allocation size
	this->directMemAllocationSize = (size + alignment - 1) / alignment * alignment;
	
	// Allocate memory for display buffer
	rc = sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), this->directMemAllocationSize, alignment, 3, &this->directMemOff);
	
	if(rc < 0)
	{
		this->directMemAllocationSize = 0;
		return false;
	}
	
	// Map the direct memory
	rc = sceKernelMapDirectMemory(&this->videoMem, this->directMemAllocationSize, 0x33, 0, this->directMemOff, alignment);
	
	if(rc < 0)
	{
		sceKernelReleaseDirectMemory(this->directMemOff, this->directMemAllocationSize);
		
		this->directMemOff = 0;
		this->directMemAllocationSize = 0;
		
		return false;
	}
	
	// Set the stack pointer to the beginning of the buffer
	this->videoMemSP = (uintptr_t)this->videoMem;
	return true;
}

void Scene2D::deallocateVideoMem()
{
	// Unmap, then free the direct memory
	if(this->videoMem && this->directMemAllocationSize)
		sceKernelMunmap(this->videoMem, this->directMemAllocationSize);
	sceKernelReleaseDirectMemory(this->directMemOff, this->directMemAllocationSize);
	
	// Zero out meta data
	this->videoMem = 0;
	this->videoMemSP = 0;
	this->directMemOff = 0;
	this->directMemAllocationSize = 0;
	
	// Free the frame buffer array (allocated with new[])
	delete[] this->frameBuffers;
	this->frameBuffers = 0;
}

void Scene2D::SetActiveFrameBuffer(int index)
{
	this->activeFrameBufferIdx = index;
}

void Scene2D::SubmitFlip(int frameID)
{
	sceVideoOutSubmitFlip(this->video, this->activeFrameBufferIdx, ORBIS_VIDEO_OUT_FLIP_VSYNC, frameID);
}

void Scene2D::FrameWait(int frameID)
{
	OrbisKernelEvent evt;
	int count;
	
	// If the video handle is not initialized, bail out. This is mostly a failsafe, this should never happen.
	if(this->video == 0)
		return;
		
	for(;;)
	{
		OrbisVideoOutFlipStatus flipStatus;
		
		// Get the flip status and check the arg for the given frame ID.
		// On failure flipStatus is undefined: stop waiting.
		if(sceVideoOutGetFlipStatus(video, &flipStatus) < 0)
			break;
		
		if(flipStatus.flipArg == frameID)
			break;
			
		// Wait on next flip event
		if(sceKernelWaitEqueue(this->flipQueue, &evt, 1, &count, 0) != 0)
			break;
	}
}

void Scene2D::FrameBufferSwap()
{
	// Swap the frame buffer for some perf
	this->activeFrameBufferIdx = (this->activeFrameBufferIdx + 1) % 2;
}

void Scene2D::FrameBufferClear()
{
	// Clear the screen with a white frame buffer
	Color blank = { 255, 255, 255 };
	FrameBufferFill(blank);
}

#ifdef GRAPHICS_USES_FONT
bool Scene2D::InitFont(FT_Face *face, const char *fontPath, int fontSize)
{
	int rc;
	
	rc = FT_New_Face(this->ftLib, fontPath, 0, face);
	
	if(rc < 0)
		return false;

	rc = FT_Set_Pixel_Sizes(*face, 0, fontSize);
	
	if(rc < 0)
		return false;
	
	return true;
}
#endif

void Scene2D::FrameBufferFill(Color color)
{
	DrawRectangle(0, 0, this->width, this->height, color);
}

static Color tinted(Color c, Color toward, int percent)
{
	Color out = {
		(uint8_t)(c.r + (toward.r - c.r) * percent / 100),
		(uint8_t)(c.g + (toward.g - c.g) * percent / 100),
		(uint8_t)(c.b + (toward.b - c.b) * percent / 100),
	};
	return out;
}

void Scene2D::DrawPixel(int x, int y, Color color)
{
	// Get pixel location based on pitch
	int pixel = (y * this->width) + x;
	
	if(this->tintPercent)
		color = tinted(color, this->tintColor, this->tintPercent);

	// Encode to 24-bit color
	uint32_t encodedColor = 0x80000000 + (color.r << 16) + (color.g << 8) + color.b;
	
	// Draw to the frame buffer
	((uint32_t *)this->frameBuffers[this->activeFrameBufferIdx])[pixel] = encodedColor;
}

void Scene2D::DrawRectangle(int x, int y, int w, int h, Color color)
{
	/* Encodes the color once, then fills each row with one run of stores
	   (same pixels as calling DrawPixel for each one, much faster on a
	   full-screen background). */
	if(x < 0) { w += x; x = 0; }
	if(y < 0) { h += y; y = 0; }
	if(x + w > this->width)  w = this->width - x;
	if(y + h > this->height) h = this->height - y;
	if(w <= 0 || h <= 0)
		return;
	if(this->tintPercent)
		color = tinted(color, this->tintColor, this->tintPercent);
	
	uint32_t encodedColor = 0x80000000u
		+ ((uint32_t)color.r << 16)
		+ ((uint32_t)color.g << 8)
		+ (uint32_t)color.b;
	uint32_t* fb = (uint32_t*)this->frameBuffers[this->activeFrameBufferIdx];

	for(int row = 0; row < h; row++)
	{
		uint32_t* p = fb + (size_t)(y + row) * this->width + x;
		for(int col = 0; col < w; col++)
			p[col] = encodedColor;
	}
}

void Scene2D::SetTint(Color toward, int percent)
{
	/* Dims what is drawn next (the background of a dialog) without reading
	   the frame buffer back: video memory is very slow to read. */
	this->tintColor = toward;
	this->tintPercent = percent;
}

#ifdef GRAPHICS_USES_FONT
/* Rendered glyphs of the face and size last used: FreeType renders each
   character once, not at every draw (a screen of text is redrawn at each
   key press). */
struct CachedGlyph
{
	bool ready;
	int left, top, width, rows, advance;
	uint8_t* bitmap;
};

static FT_Face cacheFace;
static FT_UShort cachePpem;
static CachedGlyph glyphCache[256];

static const CachedGlyph* getGlyph(FT_Face face, char c)
{
	if(face != cacheFace || face->size->metrics.y_ppem != cachePpem)
	{
		for(int i = 0; i < 256; i++)
			free(glyphCache[i].bitmap);
		memset(glyphCache, 0, sizeof(glyphCache));
		cacheFace = face;
		cachePpem = face->size->metrics.y_ppem;
	}
	CachedGlyph* g = &glyphCache[(unsigned char)c];
	if(g->ready)
		return g;

	// Get the glyph for the ASCII code, then load and render it in 8-bit color
	FT_GlyphSlot slot = face->glyph;
	FT_UInt glyph_index = FT_Get_Char_Index(face, c);
	if(FT_Load_Glyph(face, glyph_index, FT_LOAD_DEFAULT) || FT_Render_Glyph(slot, ft_render_mode_normal))
		return NULL;

	size_t size = (size_t)slot->bitmap.width * slot->bitmap.rows;
	g->bitmap = (uint8_t*)malloc(size ? size : 1);
	if(!g->bitmap)
		return NULL;
	memcpy(g->bitmap, slot->bitmap.buffer, size);
	g->left = slot->bitmap_left;
	g->top = slot->bitmap_top;
	g->width = slot->bitmap.width;
	g->rows = slot->bitmap.rows;
	g->advance = slot->advance.x >> 6;
	g->ready = true;
	return g;
}

void Scene2D::DrawText(char *txt, FT_Face face, int startX, int startY, Color bgColor, Color fgColor)
{
	int xOffset = 0;
	int yOffset = 0;
	size_t len = strlen(txt);
	
	// Iterate each character of the text to write to the screen
	for(size_t n = 0; n < len; n++)
	{
		// A newline moves down by the line height of the face
		if (txt[n] == '\n')
		{
			xOffset = 0;
			yOffset += face->size->metrics.height >> 6;
			continue;
		}

		const CachedGlyph* g = getGlyph(face, txt[n]);
		if(!g)
			continue;

		// Write the bitmap to the frame buffer
		for (int yPos = 0; yPos < g->rows; yPos++)
		{
			for (int xPos = 0; xPos < g->width; xPos++)
			{
				uint8_t pixel = g->bitmap[(yPos * g->width) + xPos];

				// Get new pixel coordinates to account for the character position and baseline, as well as newlines
				int x = startX + xPos + xOffset + g->left;
				int y = startY + yPos + yOffset - g->top;

				// Linearly interpolate between the foreground and background for smoother rendering
				uint8_t r = (pixel * fgColor.r + (255 - pixel) * bgColor.r) / 255;
				uint8_t gr = (pixel * fgColor.g + (255 - pixel) * bgColor.g) / 255;
				uint8_t b = (pixel * fgColor.b + (255 - pixel) * bgColor.b) / 255;

				// Create new color struct with lerp'd values
				Color finalColor = { r, gr, b };

				// We need to do bounds checking before commiting the pixel write due to our transformations, or we
				// could write out-of-bounds of the frame buffer
				if (x < 0 || y < 0 || x >= this->width || y >= this->height)
					continue;

				// If the pixel in the bitmap isn't blank, we'll draw it
				if(pixel != 0x00)
					this->DrawPixel(x, y, finalColor);
			}
		}

		// Increment x offset for the next character
		xOffset += g->advance;
	}
}

void Scene2D::GetTextDimensions(char *txt, FT_Face face, int& width, int& height)
{
	width = 0;
	height = 0;
	int xOffset = 0;
	int yOffset = 0;
	size_t len = strlen(txt);
	
	for(size_t n = 0; n < len; n++)
	{
		// A newline moves down by the line height of the face
		if (txt[n] == '\n')
		{
			xOffset = 0;
			yOffset += face->size->metrics.height >> 6;
			continue;
		}

		const CachedGlyph* g = getGlyph(face, txt[n]);
		if(!g)
			continue;

		// Increment x offset for the next character
		xOffset += g->advance;

		if(xOffset >= width)
			width = xOffset;
		height = yOffset + (face->size->metrics.height >> 6);
	}
}
#endif

