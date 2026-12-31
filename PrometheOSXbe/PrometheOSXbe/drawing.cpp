#include "drawing.h"
#include "context.h"
#include "math.h"
#include "utils.h"
#include "meshUtility.h"
#include "stringUtility.h"
#include "theme.h"
#include "pointerMap.h"
#include "xmvPlayer.h"
#include "vertexContainer.h"
#include "crc32.h"

#include <xgraphics.h>

#define SSFN_IMPLEMENTATION
#define SFFN_MAXLINES 8192
#define SSFN_memcmp memcmp
#define SSFN_memset memset
#define SSFN_realloc realloc
#define SSFN_free free
#include "ssfn.h"

// Skins use PNG and JPEG only
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ASSERT(x)
#include "stb_image.h"

#define STBIW_crc32 crc32::calculate
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

namespace {
ssfn_t* mFontContext = NULL;
}

inline unsigned char lerp(unsigned char a, unsigned char b, float t) {
    return (unsigned char)(a + t * (b - a));
}

inline int length(int a, int b) {
    return (a * a) + (b * b);
}

void drawing::swizzle(const void* src, const uint32_t& depth, const uint32_t& width, const uint32_t& height, void* dest) {
    for (UINT y = 0; y < height; y++) {
        UINT sy = 0;
        if (y < width) {
            for (int bit = 0; bit < 16; bit++)
                sy |= ((y >> bit) & 1) << (2 * bit);
            sy <<= 1; // y counts twice
        } else {
            UINT y_mask = y % width;
            for (int bit = 0; bit < 16; bit++)
                sy |= ((y_mask >> bit) & 1) << (2 * bit);
            sy <<= 1; // y counts twice
            sy += (y / width) * width * width;
        }
        BYTE* s = (BYTE*)src + y * width * depth;
        for (UINT x = 0; x < width; x++) {
            UINT sx = 0;
            if (x < height * 2) {
                for (int bit = 0; bit < 16; bit++)
                    sx |= ((x >> bit) & 1) << (2 * bit);
            } else {
                int x_mask = x % (2 * height);
                for (int bit = 0; bit < 16; bit++)
                    sx |= ((x_mask >> bit) & 1) << (2 * bit);
                sx += (x / (2 * height)) * 2 * height * height;
            }
            BYTE* d = (BYTE*)dest + (sx + sy) * depth;
            for (unsigned int i = 0; i < depth; ++i)
                *d++ = *s++;
        }
    }
}

image* drawing::createImage(uint8_t* imageData, D3DFORMAT format, int width, int height) {
    image* imageToAdd = new image();
    imageToAdd->width = width;
    imageToAdd->height = height;

    if (FAILED(D3DXCreateTexture(context::getD3dDevice(), imageToAdd->width, imageToAdd->height, 1, 0, format,
            D3DPOOL_DEFAULT, &imageToAdd->texture))) {
        delete (imageToAdd);
        return NULL;
    }

    D3DSURFACE_DESC surfaceDesc;
    imageToAdd->texture->GetLevelDesc(0, &surfaceDesc);

    imageToAdd->uvRect =
        math::rectF(0, 0, imageToAdd->width / (float)surfaceDesc.Width, imageToAdd->height / (float)surfaceDesc.Height);

    D3DLOCKED_RECT lockedRect;
    if (SUCCEEDED(imageToAdd->texture->LockRect(0, &lockedRect, NULL, 0))) {
        uint8_t* tempBuffer = (uint8_t*)malloc(surfaceDesc.Size);
        memset(tempBuffer, 0, surfaceDesc.Size);
        uint8_t* src = imageData;
        uint8_t* dst = tempBuffer;
        for (int32_t y = 0; y < imageToAdd->height; y++) {
            memcpy(dst, src, imageToAdd->width * 4);
            src += imageToAdd->width * 4;
            dst += surfaceDesc.Width * 4;
        }
        swizzle(tempBuffer, 4, surfaceDesc.Width, surfaceDesc.Height, lockedRect.pBits);
        free(tempBuffer);
        imageToAdd->texture->UnlockRect(0);
    }

    return imageToAdd;
}

void drawing::addImage(const char* key, uint8_t* imageData, D3DFORMAT format, int width, int height) {
    image* imageToAdd = createImage(imageData, format, width, height);
    context::getImageMap()->add(key, imageToAdd);
}

uint64_t drawing::getImageMemUse(const char* key) {
    image* imageInfo = context::getImageMap()->get(key);
    if (imageInfo == NULL) {
        return 0;
    }
    return utils::roundUpToNextPowerOf2(imageInfo->width) * utils::roundUpToNextPowerOf2(imageInfo->height) * 4;
}

void drawing::removeImage(const char* key) {
    image* imageToRemove = context::getImageMap()->get(key);
    if (imageToRemove != NULL) {
        context::getImageMap()->removeKey(key);
    }
}

bool drawing::loadImage(const char* buffer, uint32_t length, const char* key) {
    int width;
    int height;
    uint8_t* imageData =
        (uint8_t*)stbi_load_from_memory((const stbi_uc*)buffer, length, &width, &height, NULL, STBI_rgb_alpha);
    if (imageData == NULL) {
        return false;
    }
    addImage(key, imageData, D3DFMT_A8B8G8R8, width, height);
    free(imageData);
    return true;
}

bool drawing::loadFont(const uint8_t* data) {
    if (mFontContext == NULL) {
        mFontContext = (ssfn_t*)malloc(sizeof(ssfn_t));
        memset(mFontContext, 0, sizeof(ssfn_t));
    }

    int result = ssfn_load(mFontContext, data);
    return result == 0;
}

void drawing::clearBackground() {
    // char* backgroundName = stringUtility::formatString("background");

    uint32_t backgroundColor = theme::getBackgroundColor();
    context::getD3dDevice()->Clear(
        0L, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, (0xff << 24) | backgroundColor, 1.0f, 0L);

    math::rectF uvRect;
    uvRect.x = 0;
    uvRect.y = 0;
    uvRect.width = (float)xmvPlayer::getWidth();
    uvRect.height = (float)xmvPlayer::getHeight();

    int x = 0;
    int y = 0;
    int height = context::getBufferHeight();
    int width = context::getBufferWidth();

    LPDIRECT3DTEXTURE8 texture = xmvPlayer::advanceFrameForTexturing();
    if (texture != NULL) {
        vertexContainer* vertices = new vertexContainer();
        float newY = (float)context::getBufferHeight() - (y + height);
        meshUtility::appendQuadXY(vertices, math::vec3F((float)x - 0.5f, newY - 0.5f, 0),
            math::sizeF((float)width, (float)height), uvRect, 0xFFFFFFFF);

        context::getD3dDevice()->SetTexture(0, texture);
        context::getD3dDevice()->DrawPrimitiveUP(
            D3DPT_TRIANGLELIST, (vertices->size() / sizeof(vertex)) / 3, vertices->get(), sizeof(vertex));
        delete (vertices);
    } else {
        drawImage(
            "background", theme::getBackgroundImageTint(), 0, 0, context::getBufferWidth(), context::getBufferHeight());
    }

    drawImage("background-overlay", theme::getBackgroundOverlayImageTint(), 0, 0, context::getBufferWidth(),
        context::getBufferHeight());
}

bool drawing::imageExists(const char* key) {
    image* result = context::getImageMap()->get(key);
    return result != NULL;
}

image* drawing::getImage(const char* key) {
    image* result = context::getImageMap()->get(key);
    return result;
}

void drawing::drawImage(image* image, uint32_t tint, int x, int y, int width, int height) {
    if (image == NULL) {
        return;
    }
    vertexContainer* vertices = new vertexContainer();
    float newY = (float)context::getBufferHeight() - (y + height);
    meshUtility::appendQuadXY(vertices, math::vec3F((float)x - 0.5f, newY - 0.5f, 0),
        math::sizeF((float)width, (float)height), image->uvRect, tint);
    context::getD3dDevice()->SetTexture(0, image->texture);
    context::getD3dDevice()->DrawPrimitiveUP(
        D3DPT_TRIANGLELIST, (vertices->size() / sizeof(vertex)) / 3, vertices->get(), sizeof(vertex));
    delete (vertices);
}

void drawing::drawImage(image* image, uint32_t tint, int x, int y) {
    if (image == NULL) {
        return;
    }
    drawImage(image, tint, x, y, image->width, image->height);
}

void drawing::drawImage(const char* imageKey, uint32_t tint, int x, int y, int width, int height) {
    image* imageToDraw = getImage(imageKey);
    if (imageToDraw == NULL) {
        return;
    }
    drawImage(imageToDraw, tint, x, y, width, height);
}

void drawing::drawImage(const char* imageKey, uint32_t tint, int x, int y) {
    image* imageToDraw = getImage(imageKey);
    if (imageToDraw == NULL) {
        return;
    }
    drawImage(imageToDraw, tint, x, y);
}

void drawing::drawNinePatch(const char* imageKey, uint32_t tint, int x, int y, int width, int height) {
    image* imageToDraw = getImage(imageKey);
    if (imageToDraw == NULL) {
        return;
    }
    vertexContainer* vertices = new vertexContainer();
    float newY = (float)context::getBufferHeight() - (y + height);
    meshUtility::appendNinePatchXY(vertices, math::vec3F((float)x - 0.5f, newY - 0.5f, 0),
        math::sizeF((float)width, (float)height), imageToDraw->uvRect, tint);
    context::getD3dDevice()->SetTexture(0, imageToDraw->texture);
    context::getD3dDevice()->DrawPrimitiveUP(
        D3DPT_TRIANGLELIST, (vertices->size() / sizeof(vertex)) / 3, vertices->get(), sizeof(vertex));
    delete (vertices);
}

image* drawing::renderRoundedRect(const char* cacheKey, uint32_t width, uint32_t height, uint32_t cornerRadius,
    uint32_t fillColor, uint32_t strokeColor, uint32_t strokeWidth) {
    if (imageExists(cacheKey) == false) {
        uint32_t* imageData = (uint32_t*)malloc(width * height * 4);

        int widthMinus1 = width - 1;
        int heightMinus1 = height - 1;
        for (unsigned int y = 0; y < height; y++) {
            float gradient = (float)y / height;
            for (unsigned int x = 0; x < width; x++) {
                unsigned int color = 0x00000000;

                bool isInsideRect =
                    (y >= cornerRadius && y < height - cornerRadius) || (x >= cornerRadius && x < width - cornerRadius);
                int topLeftCornerLength = length(y - cornerRadius, x - cornerRadius);
                int topRightCornerLength = length(y - cornerRadius, x - (widthMinus1 - cornerRadius));
                int bottomLeftCornerLength = length(y - (heightMinus1 - cornerRadius), x - cornerRadius);
                int bottomRightCornerLength =
                    length(y - (heightMinus1 - cornerRadius), x - (widthMinus1 - cornerRadius));
                int cornerRadiusSquared = cornerRadius * cornerRadius;

                bool isInsideTopLeftCorner = topLeftCornerLength < cornerRadiusSquared;
                bool isInsideTopRightCorner = topRightCornerLength < cornerRadiusSquared;
                bool isInsideBottomLeftCorner = bottomLeftCornerLength < cornerRadiusSquared;
                bool isInsideBottomRightCorner = bottomRightCornerLength < cornerRadiusSquared;
                if (isInsideRect || isInsideTopLeftCorner || isInsideTopRightCorner || isInsideBottomLeftCorner ||
                    isInsideBottomRightCorner) {
                    color = fillColor;
                }
                imageData[(y * width) + x] = color;
            }
        }

        if (strokeWidth > 0) {
            for (uint32_t y = 0; y < height; y++) {
                int count = 0;
                for (uint32_t x = 0; x < width; x++) {
                    uint32_t color = imageData[(y * width) + x];
                    if (count == strokeWidth) {
                        break;
                    }
                    if (color > 0) {
                        imageData[(y * width) + x] = strokeColor;
                        imageData[(y * width) + (width - 1) - x] = strokeColor;
                        count++;
                    }
                }
            }

            for (uint32_t x = 0; x < width; x++) {
                int count = 0;
                for (uint32_t y = 0; y < height; y++) {
                    uint32_t color = imageData[(y * width) + x];
                    if (count == strokeWidth) {
                        break;
                    }
                    if (color > 0) {
                        imageData[(y * width) + x] = strokeColor;
                        imageData[(((height - 1) - y) * width) + x] = strokeColor;
                        count++;
                    }
                }
            }
        }
        addImage(cacheKey, (uint8_t*)imageData, D3DFMT_A8R8G8B8, width, height);
        free(imageData);
    }
    return getImage(cacheKey);
}

bitmapFont* drawing::generateBitmapFont(
    const char* fontName, int fontStyle, int fontSize, int lineHeight, int spacing, int textureDimension) {
    bitmapFont* font = new bitmapFont();
    font->charMap = new pointerMap<math::rectI*>(true);

    ssfn_select(mFontContext, SSFN_FAMILY_ANY, fontName, fontStyle, fontSize);

    int textureWidth = textureDimension;
    int textureHeight = textureDimension;

    uint32_t* imageData = (uint32_t*)malloc(textureWidth * textureHeight * 4);
    memset(imageData, 0, textureWidth * textureHeight * 4);

    int x = 2;
    int y = 2;

    char* charsToEncode = " !\"#$%&'()*+,-./"
                        "0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~"
                        "\xC2\xA1\xC2\xA2\xC2\xA3\xC2\xA4\xC2\xA5\xC2\xA6\xC2\xA7\xC2\xA8\xC2\xA9\xC2\xAA\xC2\xAB\xC2"
                        "\xAC\xC2\xAD\xC2\xAE\xC2\xAF\xC2\xB0\xC2\xB1\xC2\xB2\xC2\xB3\xC2\xB4\xC2\xB5\xC2\xB6";
    char* currentCharPos = charsToEncode;
    while (*currentCharPos) {
        char* nextCharPos = currentCharPos;
        uint32_t unicode = ssfn_utf8(&nextCharPos);

        int32_t length = nextCharPos - currentCharPos;
        char* currentChar = (char*)malloc(length + 1);
        memcpy(currentChar, currentCharPos, length);
        currentChar[length] = 0;

        currentCharPos = nextCharPos;

        Bounds bounds;
        int ret = ssfn_bbox(mFontContext, currentChar, &bounds.width, &bounds.height, &bounds.left, &bounds.top);
        if (ret != 0) {
            free(currentChar);
            continue;
        }

        if ((x + bounds.width + 2) > textureWidth) {
            x = 2;
            y = y + bounds.height + 2;
        }

        math::rectI* rect = new math::rectI();
        rect->x = x;
        rect->y = y;
        rect->width = bounds.width;
        rect->height = bounds.height;

        char* unicodeString = stringUtility::formatString("%i", unicode);
        font->charMap->add(unicodeString, rect);
        free(unicodeString);

        ssfn_buf_t buffer;
        memset(&buffer, 0, sizeof(buffer));
        buffer.ptr = (uint8_t*)imageData;
        buffer.x = x + bounds.left;
        buffer.y = y + bounds.top;
        buffer.w = textureWidth;
        buffer.h = textureHeight;
        buffer.p = textureWidth * 4;
        buffer.bg = 0xffffffff;
        buffer.fg = 0xffffffff;

        ssfn_render(mFontContext, &buffer, currentChar);

        x = x + bounds.width + 2;
        free(currentChar);
    }

    font->image = createImage((uint8_t*)imageData, D3DFMT_A8R8G8B8, textureWidth, textureHeight);
    font->lineHeight = lineHeight;
    font->spacing = spacing;
    free(imageData);

    return font;
}

void drawing::measureBitmapString(bitmapFont* font, const char* message, int* width, int* height) {
    image* image = font->image;

    int xPosMax = 0;

    int xPos = 0;
    int yPos = 0;

    char* currentCharPos = (char*)message;
    while (*currentCharPos) {
        char* nextCharPos = currentCharPos;
        uint32_t unicode = ssfn_utf8(&nextCharPos);

        currentCharPos = nextCharPos;

        if (unicode == '\n') {
            xPos = 0;
            yPos += font->lineHeight;
            continue;
        }

        char* unicodeString = stringUtility::formatString("%i", unicode);
        math::rectI* rect = font->charMap->get(unicodeString);
        free(unicodeString);
        if (rect == NULL) {
            continue;
        }

        xPos = xPos + rect->width + font->spacing;
        xPosMax = max(xPosMax, xPos);
    }

    if (width != NULL) {
        *width = xPosMax - 2;
    }

    if (height != NULL) {
        *height = yPos + font->lineHeight;
    }
}

void drawing::measureBitmapWordWrapString(
    bitmapFont* font, const char* message, int maxWidth, int* width, int* height) {
    *height = 0;
    *width = 0;

    int textWidth;
    int textHeight;
    pointerVector<char*>* wordVector = stringUtility::split(message, " ", true);

    uint32_t index = 0;
    char* currentRow = strdup("");
    while (index < wordVector->count()) {
        char* nextRow = strlen(currentRow) > 0
            ? stringUtility::formatString("%s %s", currentRow, wordVector->get(index))
            : strdup(wordVector->get(index));
        measureBitmapString(context::getBitmapFontSmall(), nextRow, &textWidth, &textHeight);
        if (textWidth >= maxWidth) {
            if (textWidth > *width) {
                *width = textWidth;
            }
            *height += textHeight;
            utils::swapString(&currentRow, "");
            free(nextRow);
            continue;
        }
        index++;
        utils::swapString(&currentRow, nextRow);
        free(nextRow);
    }
    measureBitmapString(context::getBitmapFontSmall(), currentRow, &textWidth, &textHeight);
    if (textWidth > *width) {
        *width = textWidth;
    }
    *height += textHeight;
    free(currentRow);

    delete (wordVector);
}

pointerVector<utils::textContainer*>* drawing::wordWrapString(bitmapFont* font, const char* message, int maxWidth) {
    pointerVector<utils::textContainer*>* result = new pointerVector<utils::textContainer*>(true);

    const int MAX_LINE_WIDTH = 256;
    const int MAX_WORD_LEN = 128;

    char word_buffer[MAX_WORD_LEN];
    int word_length = 0;

    char current_line[MAX_LINE_WIDTH] = {0};
    int current_line_length = 0;

    int start_index = 0;
    int end_index = strlen(message);

    for (int index = start_index; index <= end_index; ++index) {
        char current_char = message[index];
        bool is_end_of_input = (index == end_index);
        bool is_word_delimiter = (current_char == ' ' || current_char == '\n' || is_end_of_input);

        if (!is_word_delimiter) {
            if (word_length < MAX_WORD_LEN - 1) {
                word_buffer[word_length++] = current_char;
            }
        }
        if (is_word_delimiter || is_end_of_input) {
            word_buffer[word_length] = '\0';
            if (word_length > 0) {
                char* test_line = NULL;
                if (current_line_length > 0) {
                    test_line = stringUtility::formatString("%s %s", current_line, word_buffer);
                } else {
                    test_line = strdup(word_buffer);
                }
                int textWidth;
                int textHeight;
                measureBitmapString(context::getBitmapFontSmall(), test_line, &textWidth, &textHeight);
                if (textWidth <= maxWidth) {
                    strcpy(current_line, test_line);
                    current_line_length = strlen(current_line);
                } else {
                    utils::textContainer* line = new utils::textContainer(current_line, textWidth, textHeight);
                    result->add(line);
                    strcpy(current_line, word_buffer);
                    current_line_length = strlen(current_line);
                }
                word_length = 0;
                free(test_line);
            }
            if (current_char == '\n') {
                if (current_line_length > 0) {
                    int textWidth;
                    int textHeight;
                    measureBitmapString(context::getBitmapFontSmall(), current_line, &textWidth, &textHeight);
                    utils::textContainer* line = new utils::textContainer(current_line, textWidth, textHeight);
                    result->add(line);
                    current_line[0] = '\0';
                    current_line_length = 0;
                }
                if (index + 1 < end_index && message[index + 1] == '\n') {
                    ++index;
                    utils::textContainer* line = new utils::textContainer("", 0, font->lineHeight);
                    result->add(line);
                }
            }
            if (is_end_of_input && current_line_length > 0) {
                int textWidth;
                int textHeight;
                measureBitmapString(context::getBitmapFontSmall(), current_line, &textWidth, &textHeight);
                utils::textContainer* line = new utils::textContainer(current_line, textWidth, textHeight);
                result->add(line);
                current_line[0] = '\0';
                current_line_length = 0;
            }
        }
    }

    if (word_length > 0 && current_line_length == 0)
    {
        strcpy(current_line, word_buffer);
        current_line_length = word_length;

        int textWidth;
        int textHeight;
        measureBitmapString(context::getBitmapFontSmall(), current_line, &textWidth, &textHeight);
        utils::textContainer* line = new utils::textContainer(current_line, textWidth, textHeight);
        result->add(line);
    }
    
    return result;
}

void drawing::drawBitmapString(bitmapFont* font, const char* message, uint32_t color, int x, int y) {
    vertexContainer* vertices = new vertexContainer();
    image* image = font->image;

    int xPos = x;
    int yPos = y;

    char* currentCharPos = (char*)message;
    while (*currentCharPos) {
        char* nextCharPos = currentCharPos;
        uint32_t unicode = ssfn_utf8(&nextCharPos);

        int32_t length = nextCharPos - currentCharPos;
        char* currentChar = (char*)malloc(length + 1);
        memcpy(currentChar, currentCharPos, length);
        currentChar[length] = 0;

        currentCharPos = nextCharPos;

        if (stringUtility::equals(currentChar, "\n", false) == true) {
            free(currentChar);
            xPos = x;
            yPos += font->lineHeight;
            continue;
        }

        char* unicodeString = stringUtility::formatString("%i", unicode);
        math::rectI* rect = font->charMap->get(unicodeString);
        free(unicodeString);
        if (rect == NULL) {
            free(currentChar);
            continue;
        }

        math::rectF uvRect;
        uvRect.x = rect->x / (float)image->width;
        uvRect.y = rect->y / (float)image->height;
        uvRect.width = rect->width / (float)image->width;
        uvRect.height = rect->height / (float)image->height;

        uint32_t charColor = color;
        if (unicode == 161) {
            charColor = theme::getJoyButtonAColor();
        } else if (unicode == 162) {
            charColor = theme::getJoyButtonBColor();
        } else if (unicode == 163) {
            charColor = theme::getJoyButtonXColor();
        } else if (unicode == 164) {
            charColor = theme::getJoyButtonYColor();
        } else if (unicode == 182) {
            charColor = theme::getJoyButtonBlackColor();
        } else if (unicode == 181) {
            charColor = theme::getJoyButtonWhiteColor();
        }

        float newY = (float)context::getBufferHeight() - (yPos + rect->height);
        meshUtility::appendQuadXY(vertices, math::vec3F((float)xPos - 0.5f, newY - 0.5f, 0),
            math::sizeF((float)rect->width, (float)rect->height), uvRect, charColor);

        xPos = xPos + rect->width + font->spacing;
        free(currentChar);
    }

    if (vertices->size() > 0) {
        context::getD3dDevice()->SetTexture(0, image->texture);
        context::getD3dDevice()->DrawPrimitiveUP(
            D3DPT_TRIANGLELIST, (vertices->size() / sizeof(vertex)) / 3, vertices->get(), sizeof(vertex));
    }
    delete (vertices);
}

void drawing::drawHorizontalLine(uint32_t color, int x, int y, int width, int height)
{
    char* cacheKey = stringUtility::formatString("drawHorizontalLine-%02x-%02x", width, height);
    image* image = renderHorizontalLine(cacheKey, color, width, height);
    drawImage(image, color, x, y);
    free(cacheKey);
}

image* drawing::renderHorizontalLine(const char* cacheKey, unsigned int color, int width, int height)
{
    if (imageExists(cacheKey) == false)
    {
        uint32_t* imageData = (uint32_t*)malloc(width * height * 4);
        for (int i = 0; i < width * height; i++)
        {
            imageData[i] = color;
        }
        addImage(cacheKey, (uint8_t*)imageData, D3DFMT_A8R8G8B8, width, height);
        free(imageData);
    }
    return getImage(cacheKey);
}

void drawing::drawBitmapStringAligned(
    bitmapFont* font, const char* message, uint32_t color, horizAlignment hAlign, int x, int y, int width) {
    int textWidth = 0;
    measureBitmapString(font, message, &textWidth, NULL);

    int xPos = x;
    if (hAlign == horizAlignmentCenter) {
        xPos = x + ((width - textWidth) / 2);
    } else if (hAlign == horizAlignmentRight) {
        xPos = x + (width - textWidth);
    }

    drawBitmapString(font, message, color, xPos, y);
}

namespace {

static uint8_t* captureBackBufferRgba(uint32_t* outWidth, uint32_t* outHeight) {
    uint8_t* linear = NULL;

    IDirect3DSurface8* backBuffer = NULL;
    context::getD3dDevice()->GetBackBuffer(-1, D3DBACKBUFFER_TYPE_MONO, &backBuffer);
    D3DSURFACE_DESC desc;
    backBuffer->GetDesc(&desc);

    IDirect3DSurface8* linearSurface = NULL;
    IDirect3DSurface8* surface = backBuffer;
    if (desc.Width != 1920 || desc.Height != 1080) {
        if (context::getD3dDevice()->CreateImageSurface(desc.Width, desc.Height, D3DFMT_LIN_X8R8G8B8, &linearSurface) >= 0) {
            context::getD3dDevice()->CopyRects(backBuffer, NULL, 0, linearSurface, NULL);
            surface = linearSurface;
        }
    }

    D3DLOCKED_RECT lockedRect;
    if (surface->LockRect(&lockedRect, NULL, D3DLOCK_READONLY) >= 0) {
        const uint32_t w = desc.Width;
        const uint32_t h = desc.Height;
        linear = (uint8_t*)malloc(w * h * 4);
        if (linear != NULL) {
            for (uint32_t y = 0; y < h; ++y) {
                uint8_t* srcRow = (uint8_t*)lockedRect.pBits + y * lockedRect.Pitch;
                uint8_t* dstRow = linear + y * w * 4;
                for (uint32_t x = 0; x < w; ++x) {
                    uint8_t* src = srcRow + x * 4;
                    uint8_t* dst = dstRow + x * 4;
                    dst[0] = src[2];
                    dst[1] = src[1];
                    dst[2] = src[0];
                    dst[3] = 255;
                }
            }
        }
        *outWidth = w;
        *outHeight = h;
        surface->UnlockRect();
    }

    backBuffer->Release();
    if (linearSurface != NULL) {
        linearSurface->Release();
    }

    return linear;
}

} // namespace

utils::dataContainer* drawing::takeScreenshot() {
    uint32_t width = 0;
    uint32_t height = 0;
    uint8_t* linear = captureBackBufferRgba(&width, &height);
    if (linear == NULL) {
        return NULL;
    }

    int fileSize = 0;
    char* pngData = (char*)stbi_write_png_to_mem(linear, width * 4, width, height, 4, &fileSize);
    free(linear);

    if (pngData == NULL) {
        return NULL;
    }

    utils::dataContainer* result = new utils::dataContainer(pngData, fileSize, fileSize);
    free(pngData);
    return result;
}

namespace {

static uint16_t* sRvPrev = NULL;
static uint32_t sRvPrevW = 0;
static uint32_t sRvPrevH = 0;
static uint32_t sRvPrevDetail = 0;
static uint32_t sRvSeq = 0;

static void rvPut16(uint8_t* p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void rvPut32(uint8_t* p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

} // namespace

// Remote View frame: 'R','V', key flag, 0, seq u32, base u32, width u16, height u16, then u16 tokens
// XORed into the previous frame:
//   0x8000|n      n unchanged pixels
//   0x4000|n, v   v repeated n times
//   n, v...       n values
utils::dataContainer* drawing::takeRemoteViewFrame(uint32_t base, uint32_t detail) {
    if (detail < 1 || detail > 4) {
        detail = 2;
    }

    IDirect3DSurface8* backBuffer = NULL;
    context::getD3dDevice()->GetBackBuffer(-1, D3DBACKBUFFER_TYPE_MONO, &backBuffer);
    if (backBuffer == NULL) {
        return NULL;
    }
    D3DSURFACE_DESC desc;
    backBuffer->GetDesc(&desc);

    IDirect3DSurface8* linearSurface = NULL;
    IDirect3DSurface8* surface = backBuffer;
    if (desc.Width != 1920 || desc.Height != 1080) {
        if (context::getD3dDevice()->CreateImageSurface(desc.Width, desc.Height, D3DFMT_LIN_X8R8G8B8, &linearSurface) >= 0) {
            context::getD3dDevice()->CopyRects(backBuffer, NULL, 0, linearSurface, NULL);
            surface = linearSurface;
        }
    }

    const uint32_t srcW = desc.Width;
    const uint32_t srcH = desc.Height;
    const uint32_t step = ((srcW + 719) / 720) * detail;
    const uint32_t w = srcW / step;
    const uint32_t h = srcH / step;
    const uint32_t n = w * h;
    const uint32_t off = step / 2;

    uint16_t* cur = (uint16_t*)malloc(n * 2);
    bool captured = false;
    D3DLOCKED_RECT lockedRect;
    if (cur != NULL && surface->LockRect(&lockedRect, NULL, D3DLOCK_READONLY) >= 0) {
        uint16_t* out = cur;
        for (uint32_t y = 0; y < h; ++y) {
            const uint8_t* row0 = (const uint8_t*)lockedRect.pBits + (y * step) * lockedRect.Pitch;
            const uint8_t* row1 = (const uint8_t*)lockedRect.pBits + (y * step + off) * lockedRect.Pitch;
            for (uint32_t x = 0; x < w; ++x) {
                const uint32_t sx = x * step;
                const uint32_t p0 = *(const uint32_t*)(row0 + sx * 4);
                const uint32_t p1 = *(const uint32_t*)(row0 + (sx + off) * 4);
                const uint32_t p2 = *(const uint32_t*)(row1 + sx * 4);
                const uint32_t p3 = *(const uint32_t*)(row1 + (sx + off) * 4);
                const uint32_t r = (((p0 >> 16) & 255) + ((p1 >> 16) & 255) + ((p2 >> 16) & 255) + ((p3 >> 16) & 255)) >> 2;
                const uint32_t g = (((p0 >> 8) & 255) + ((p1 >> 8) & 255) + ((p2 >> 8) & 255) + ((p3 >> 8) & 255)) >> 2;
                const uint32_t b = ((p0 & 255) + (p1 & 255) + (p2 & 255) + (p3 & 255)) >> 2;
                *out++ = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
            }
        }
        surface->UnlockRect();
        captured = true;
    }
    backBuffer->Release();
    if (linearSurface != NULL) {
        linearSurface->Release();
    }
    if (captured == false) {
        free(cur);
        return NULL;
    }

    const bool key = (base != sRvSeq || sRvPrev == NULL || sRvPrevW != w || sRvPrevH != h || sRvPrevDetail != detail);
    const uint16_t* prev = key ? NULL : sRvPrev;

    uint16_t* d = (uint16_t*)malloc(n * 2);
    uint8_t* buf = (uint8_t*)malloc(16 + n * 2 + (n / 1000 + 4) * 2);
    if (d == NULL || buf == NULL) {
        free(d);
        free(buf);
        free(cur);
        return NULL;
    }
    for (uint32_t i = 0; i < n; ++i) {
        d[i] = prev != NULL ? (uint16_t)(cur[i] ^ prev[i]) : cur[i];
    }

    uint16_t* tok = (uint16_t*)(buf + 16);
    uint32_t t = 0;
    uint32_t i = 0;
    while (i < n) {
        const uint16_t v = d[i];
        const uint32_t maxRun = v != 0 ? 0x3FFF : 0x7FFF;
        uint32_t r = 1;
        while (i + r < n && r < maxRun && d[i + r] == v) {
            r++;
        }
        if (v == 0 && r >= 2) {
            tok[t++] = (uint16_t)(0x8000 | r);
            i += r;
        } else if (v != 0 && r >= 3) {
            tok[t++] = (uint16_t)(0x4000 | r);
            tok[t++] = v;
            i += r;
        } else {
            const uint32_t start = i;
            i += r;
            while (i < n && i - start < 0x3FFF - 2) {
                const uint16_t u = d[i];
                if ((u == 0 && i + 1 < n && d[i + 1] == 0) || (u != 0 && i + 2 < n && d[i + 1] == u && d[i + 2] == u)) {
                    break;
                }
                i++;
            }
            tok[t++] = (uint16_t)(i - start);
            memcpy(tok + t, d + start, (i - start) * 2);
            t += i - start;
        }
    }
    free(d);

    const uint32_t oldSeq = sRvSeq;
    sRvSeq = oldSeq + 1;
    buf[0] = 'R';
    buf[1] = 'V';
    buf[2] = key ? 1 : 0;
    buf[3] = 0;
    rvPut32(buf + 4, sRvSeq);
    rvPut32(buf + 8, key ? 0 : oldSeq);
    rvPut16(buf + 12, w);
    rvPut16(buf + 14, h);

    free(sRvPrev);
    sRvPrev = cur;
    sRvPrevW = w;
    sRvPrevH = h;
    sRvPrevDetail = detail;

    const int size = (int)(16 + t * 2);
    utils::dataContainer* result = new utils::dataContainer((char*)buf, size, size);
    free(buf);
    return result;
}
