#include "support_def.h"

#include <cmath>
#include <cstdio>
#include <vector>

#ifdef TOPL_ENABLE_TEXTURES
// Styled menu drawing: antialiased rounded tiles with icons, drawn at load time so every backend samples the same images
// Colors are written as 0xRRGGBB and swapped into the byte order the renderers upload (red in the lowest byte)

#define TOPL_UI_SIZE 128 // button images are square, mipmaps keep them sharp when the panes are small
#define TOPL_UI_TIMELINE_SIZE 512

struct Topl_UI_Style {
	unsigned panel = 0x0F1217; // pane background, also fills the gaps between tiles
	// colors per MENU_ItemState: None, On (active), Off (disabled), Pre (pressed)
	unsigned fillTop[4] = { 0x2A303B, 0x2D5FB8, 0x191C22, 0x3D4657 };
	unsigned fillBottom[4] = { 0x1F232B, 0x214A93, 0x15181D, 0x323A49 };
	unsigned rim[4] = { 0x3A4250, 0x7AAEFF, 0x22262E, 0x66728A };
	unsigned ink[4] = { 0xD6DBE4, 0xFFFFFF, 0x4E5562, 0xFFFFFF };
	float inset = 0.06F; // gap around each tile as a fraction of the image
	float corner = 0.2F; // corner radius as a fraction of the image
	float rimWidth = 0.022F;
	float iconScale = 0.6F; // icon box as a fraction of the image
	// timeline
	unsigned track = 0x2A303B, progress = 0x4C8DFF, tick = 0x4A5263, marker = 0xF5B83D, knob = 0xEEF1F6;
};

inline uint32_t toplUI_texel(unsigned rgb){ return 0xFF000000 | ((rgb & 0xFF) << 16) | (rgb & 0xFF00) | ((rgb >> 16) & 0xFF); }

inline unsigned toplUI_mix(unsigned a, unsigned b, float t){ // blends two 0xRRGGBB colors
	if(t <= 0.0F) return a;
	if(t >= 1.0F) return b;
	unsigned c = 0;
	for(unsigned s = 0; s < 24; s += 8){
		float ca = (float)((a >> s) & 0xFF), cb = (float)((b >> s) & 0xFF);
		c |= ((unsigned)(ca + (cb - ca) * t + 0.5F) & 0xFF) << s;
	}
	return c;
}

inline float toplUI_clamp(float v){ return (v < 0.0F)? 0.0F : (v > 1.0F)? 1.0F : v; }

inline float toplUI_roundRect(float x, float y, float halfW, float halfH, float radius){ // signed distance, x and y from the center
	float qx = fabsf(x) - halfW + radius, qy = fabsf(y) - halfH + radius;
	float ox = (qx > 0.0F)? qx : 0.0F, oy = (qy > 0.0F)? qy : 0.0F;
	return sqrtf(ox * ox + oy * oy) + ((qx > qy)? ((qx < 0.0F)? qx : 0.0F) : ((qy < 0.0F)? qy : 0.0F)) - radius;
}

// Icon alpha resampled to a square of iconSize, box filtered when shrinking and bilinear when growing
inline std::vector<float> toplUI_iconCoverage(const char* iconPath, unsigned iconSize){
	std::vector<float> coverage(iconSize * iconSize, 0.0F);
	FILE* iconFile = fopen(iconPath, "rb");
	if(iconFile == NULL){
		printf("Menu icon not found: %s\n", iconPath);
		return coverage;
	}
	fclose(iconFile);

	Rasteron_Image* iconImg = loadImgOp(iconPath);
	if(iconImg == NULL || iconImg->data == NULL) return coverage;
	unsigned srcW = (_invertImage)? iconImg->height : iconImg->width; // rows are stored with the file's width
	unsigned srcH = (_invertImage)? iconImg->width : iconImg->height;
	auto alphaAt = [&](int x, int y){
		x = (x < 0)? 0 : (x >= (int)srcW)? srcW - 1 : x;
		y = (y < 0)? 0 : (y >= (int)srcH)? srcH - 1 : y;
		return (float)((*(iconImg->data + (y * srcW) + x) >> 24) & 0xFF) / 255.0F;
	};

	float scaleX = (float)srcW / iconSize, scaleY = (float)srcH / iconSize;
	for(unsigned r = 0; r < iconSize; r++)
		for(unsigned c = 0; c < iconSize; c++){
			float value = 0.0F;
			if(scaleX > 1.0F || scaleY > 1.0F){ // average every source pixel under the target pixel
				float x0 = c * scaleX, x1 = (c + 1) * scaleX, y0 = r * scaleY, y1 = (r + 1) * scaleY, total = 0.0F;
				for(int y = (int)y0; y < (int)ceilf(y1); y++)
					for(int x = (int)x0; x < (int)ceilf(x1); x++){
						float w = (fminf(x1, (float)(x + 1)) - fmaxf(x0, (float)x)) * (fminf(y1, (float)(y + 1)) - fmaxf(y0, (float)y));
						value += alphaAt(x, y) * w;
						total += w;
					}
				value = (total > 0.0F)? value / total : 0.0F;
			} else {
				float x = (c + 0.5F) * scaleX - 0.5F, y = (r + 0.5F) * scaleY - 0.5F;
				int xi = (int)floorf(x), yi = (int)floorf(y);
				float fx = x - xi, fy = y - yi;
				value = (alphaAt(xi, yi) * (1.0F - fx) + alphaAt(xi + 1, yi) * fx) * (1.0F - fy)
					+ (alphaAt(xi, yi + 1) * (1.0F - fx) + alphaAt(xi + 1, yi + 1) * fx) * fy;
			}
			coverage[r * iconSize + c] = value;
		}

	RASTERON_DEALLOC(iconImg);
	return coverage;
}

// Button images for the 4 menu states: tile with a gradient and rim, icon tinted on top
inline Rasteron_Queue* genUI_iconBtn(const char* iconPath, const Topl_UI_Style& style, unsigned size = TOPL_UI_SIZE){
	Rasteron_Queue* queue = RASTERON_QUEUE_ALLOC("button", RASTERON_SIZE(size, size), 4);

	unsigned iconSize = (unsigned)(size * style.iconScale);
	unsigned iconStart = (size - iconSize) / 2;
	std::vector<float> iconCoverage = toplUI_iconCoverage(iconPath, iconSize);

	float pixel = 1.0F / size, half = 0.5F - style.inset;
	for(unsigned s = 0; s < 4; s++){
		Rasteron_Image* frame = *(queue->frameData + s);
		for(unsigned r = 0; r < size; r++)
			for(unsigned c = 0; c < size; c++){
				float x = (c + 0.5F) * pixel - 0.5F, y = (r + 0.5F) * pixel - 0.5F;
				float dist = toplUI_roundRect(x, y, half, half, style.corner);
				float tile = toplUI_clamp(0.5F - dist / pixel);
				float rim = toplUI_clamp(0.5F - (fabsf(dist + style.rimWidth * 0.5F) - style.rimWidth * 0.5F) / pixel);

				unsigned color = toplUI_mix(style.fillTop[s], style.fillBottom[s], toplUI_clamp((y + half) / (2.0F * half)));
				color = toplUI_mix(color, style.rim[s], rim);
				color = toplUI_mix(style.panel, color, tile);
				if(r >= iconStart && r < iconStart + iconSize && c >= iconStart && c < iconStart + iconSize)
					color = toplUI_mix(color, style.ink[s], iconCoverage[(r - iconStart) * iconSize + (c - iconStart)]);

				*(frame->data + (r * size) + c) = toplUI_texel(color);
			}
	}
	return queue;
}

// Timeline bar drawn into a square image that is stretched to aspect (width over height) on screen
// progress and markers range from 0 to 1, ticks divides the track into equal sections
inline Rasteron_Image* genUI_timeline(float aspect, float progress, const std::vector<float>& markers, unsigned ticks, const Topl_UI_Style& style, unsigned size = TOPL_UI_TIMELINE_SIZE){
	Rasteron_Image* image = RASTERON_ALLOC("timeline", size, size);

	const float pixelX = aspect / size, pixelY = 1.0F / size; // screen units where the pane height is 1
	const float aa = 1.6F / 64.0F; // edge softness for a pane roughly 64 pixels tall
	const float margin = 0.5F, left = margin, right = aspect - margin; // track ends
	const float trackHalf = 0.07F, knobRadius = 0.24F, markerSize = 0.12F;
	float knobX = left + (right - left) * toplUI_clamp(progress);

	for(unsigned r = 0; r < size; r++)
		for(unsigned c = 0; c < size; c++){
			float x = (c + 0.5F) * pixelX, y = (r + 0.5F) * pixelY - 0.5F; // y is 0 on the center line
			unsigned color = style.panel;

			if(ticks > 1) for(unsigned t = 0; t <= ticks; t++){ // section ticks above and below the track
				float tx = left + (right - left) * t / ticks;
				float tickDist = fmaxf(fabsf(x - tx) - 0.015F, fabsf(y) - ((t % ticks == 0)? 0.26F : 0.18F));
				color = toplUI_mix(color, style.tick, toplUI_clamp(0.5F - tickDist / aa));
			}

			float trackDist = toplUI_roundRect(x - (left + right) * 0.5F, y, (right - left) * 0.5F + trackHalf, trackHalf, trackHalf);
			unsigned trackColor = (x <= knobX)? style.progress : style.track;
			color = toplUI_mix(color, trackColor, toplUI_clamp(0.5F - trackDist / aa));

			for(unsigned m = 0; m < markers.size(); m++){ // camera keys as small diamonds on the track
				float mx = left + (right - left) * toplUI_clamp(markers[m]);
				float markerDist = (fabsf(x - mx) + fabsf(y)) * 0.7071F - markerSize * 0.7071F;
				color = toplUI_mix(color, style.marker, toplUI_clamp(0.5F - markerDist / aa));
			}

			float knobDist = sqrtf((x - knobX) * (x - knobX) + y * y) - knobRadius;
			color = toplUI_mix(color, style.progress, toplUI_clamp(0.5F - knobDist / aa)); // ring
			color = toplUI_mix(color, style.knob, toplUI_clamp(0.5F - (knobDist + 0.05F) / aa));

			*(image->data + (r * size) + c) = toplUI_texel(color);
		}
	return image;
}

// Panel image behind the tiles of a pane
inline Rasteron_Image* genUI_panel(const Topl_UI_Style& style, unsigned size = 16){
	Rasteron_Image* image = RASTERON_ALLOC("panel", size, size);
	for(unsigned p = 0; p < size * size; p++) *(image->data + p) = toplUI_texel(style.panel);
	return image;
}

// Track position that genUI_timeline draws for a fraction across the whole image, used to map clicks back to time
inline float toplUI_timelineProgress(float aspect, float imageX){ return toplUI_clamp((imageX * aspect - 0.5F) / (aspect - 1.0F)); }
#endif

struct Topl_Sampler_UI : Topl_Sampler_Array {
#ifdef TOPL_ENABLE_TEXTURES
	Topl_Sampler_UI(enum MENU_Size s) : Topl_Sampler_Array(nullptr){ size = s; } // every element creates its own queue

	~Topl_Sampler_UI(){ RASTERON_QUEUE_DEALLOC(queue); }

	virtual void setState(unsigned short index){
		assert(queue != nullptr);
		queue->index = index % queue->frameCount;
		stateImg.setImage(queue_getImg(queue, index % queue->frameCount));
	}
	std::string getName(){ return std::string(queue->prefix); }
	unsigned short getState(){ return queue->index; }

    Topl_Sampler_2D stateImg;
protected:
	MENU_Size size;
	// Rasteron_Queue* queue = nullptr;
#endif
};

// Implementation of UI elements

struct Topl_Sampler_Button : public Topl_Sampler_UI {
#ifdef TOPL_ENABLE_TEXTURES
	Topl_Sampler_Button() : Topl_Sampler_UI(MENU_Medium){
		queue = loadUI_checkBtn(MENU_Medium); 
		Topl_Sampler_UI::setState(MENU_None);
	}

	Topl_Sampler_Button(enum MENU_Size size) : Topl_Sampler_UI(size){
		queue = loadUI_checkBtn(size); 
		Topl_Sampler_UI::setState(MENU_None);
	}

	Topl_Sampler_Button(char* iconName) : Topl_Sampler_UI(MENU_Medium){ 
		queue = loadUI_iconBtn(MENU_Medium, iconName);
		Topl_Sampler_UI::setState(MENU_None);
	}

	Topl_Sampler_Button(enum MENU_Size size, char* iconName) : Topl_Sampler_UI(size){
		queue = loadUI_iconBtn(size, iconName);
		Topl_Sampler_UI::setState(MENU_None);
	}

	Topl_Sampler_Button(const std::string& iconPath, const Topl_UI_Style& style, unsigned size = TOPL_UI_SIZE) : Topl_Sampler_UI(MENU_Large){ // styled icon from a full path
		queue = genUI_iconBtn(iconPath.c_str(), style, size);
		Topl_Sampler_UI::setState(MENU_None);
	}
#endif
};

struct Topl_Sampler_Label : public Topl_Sampler_UI {
#ifdef TOPL_ENABLE_TEXTURES
#if RASTERON_ENABLE_FONT
	Topl_Sampler_Label(Rasteron_Text textObj) : Topl_Sampler_UI(MENU_Medium){
		queue = RASTERON_QUEUE_ALLOC("label", RASTERON_SIZE(104, 104), 4); // TODO: Make size correct?
		setText(textObj);
		Topl_Sampler_UI::setState(MENU_None);
	}

	Topl_Sampler_Label(enum MENU_Size size, Rasteron_Text textObj) : Topl_Sampler_UI(size){
		queue = RASTERON_QUEUE_ALLOC("label", RASTERON_SIZE(104, 104), 4); // TODO: Make size correct?
		setText(textObj);
		Topl_Sampler_UI::setState(MENU_None);
	}

	// TODO: Include Paddings Constructors?

	void setText(Rasteron_Text textObj){ // TODO: Make this operation threaded?
		if(textObj.fontFile != "" && textObj.text != ""){
			textObjs[0] = textObj;
			textObjs[1] = { textObj.fontFile, textObj.text, UI_COLOR_ON, textObj.fgColor };
			textObjs[2] = { textObj.fontFile, textObj.text, UI_COLOR_OFF, textObj.fgColor };
			textObjs[3] = { textObj.fontFile, textObj.text, UI_COLOR_DEFAULT, textObj.fgColor };

			Rasteron_Image* textImg = textExtImgOp(&textObj, FONT_SIZE_MED, paddings);
			RASTERON_QUEUE_DEALLOC(queue);
			queue = RASTERON_QUEUE_ALLOC("label", RASTERON_SIZE(104, 104), 4); // TODO: Make size correct?
			for(unsigned short t = 0; t < 4; t++){
				Rasteron_Image* tempImg = copyImgOp(textImg);
				for(unsigned p = 0; p < textImg->width * textImg->height && t != MENU_None; p++){
					if(t == MENU_Pre && *(tempImg->data + p) != textObj.fgColor) *(tempImg->data + p) = textObjs[t].bkColor;
					else {
						double x = (1.0 / (double)tempImg->width) * (p % tempImg->width);
						double y = (1.0 / (double)tempImg->height) * (p / tempImg->width);
						if(x < 0.035 || x > 0.965 || y < 0.035 || y > 0.965) *(tempImg->data + p) = textObjs[t].bkColor;
					}
				}
				queue_addImg(queue, tempImg, t);
				RASTERON_DEALLOC(tempImg);
			}
			RASTERON_DEALLOC(textImg);

			Topl_Sampler_UI::setState(MENU_None);
		}
	}

	void setText(Rasteron_Text textObj, unsigned pads[4]){ // with updated paddings
		for(unsigned p = 0; p < 4; p++) paddings[p] = pads[p];
		setText(textObj);
	}

	// void setMessage(Rasteron_Message message){} // TODO: Enable multi-line functionality
private:
	Rasteron_Text textObjs[4]; // Default, On, Off, and Preselct States

	unsigned short paddings[4] = { 0, 0, 0, 0}; // Left, Right, Top, and Bottom paddings
#else
	Topl_Sampler_Label() : Topl_Sampler_UI(MENU_Medium) {}
#endif
#endif
};

struct Topl_Sampler_Dial : public Topl_Sampler_UI {
#ifdef TOPL_ENABLE_TEXTURES
	Topl_Sampler_Dial(unsigned short count) : Topl_Sampler_UI(MENU_Medium){ 
		queue = loadUI_dial(MENU_Medium, count); 
		Topl_Sampler_UI::setState(MENU_None);
	}

	Topl_Sampler_Dial(enum MENU_Size size, unsigned short count) : Topl_Sampler_UI(size){ 
		queue = loadUI_dial(size, count); 
		Topl_Sampler_UI::setState(MENU_None);
	}

	void setState(double x, double y){
		unsigned short index = 0;
		double minDist = 1.0;
		for(unsigned f = 0; f < queue->frameCount; f++){
			double indicX = 0.5 + sin(f * ((3.141592653 * 2) / queue->frameCount)); // x calculation
            double indicY = 0.5 + cos(f * ((3.141592653 * 2) / queue->frameCount)); // y calculation
			if(sqrt((fabs(indicX - x) * fabs(indicX - x)) + (fabs(indicY - y) * fabs(indicY - y))) < minDist){
				index = f;
				minDist = sqrt((fabs(indicX - x) * fabs(indicX - x)) + (fabs(indicY - y) * fabs(indicY - y)));
			}
		}
		Topl_Sampler_UI::setState(index);
	}
#endif
};

struct Topl_Sampler_Slider : public Topl_Sampler_UI {
#ifdef TOPL_ENABLE_TEXTURES
	Topl_Sampler_Slider(unsigned short count) : Topl_Sampler_UI(MENU_Medium){ 
		queue = loadUI_slider(MENU_Medium, count); 
		Topl_Sampler_UI::setState(MENU_None); // start positino
	}

	Topl_Sampler_Slider(enum MENU_Size size, unsigned short count) : Topl_Sampler_UI(size){ 
		queue = loadUI_slider(size, count); 
		Topl_Sampler_UI::setState(MENU_None); // start positino
	}

	void setState(double x){
		unsigned short index = 0;
		double minDist = 1.0;
		for(unsigned f = 0; f < queue->frameCount; f++){
			double sliderX = ((1.0 / ((double)queue->frameCount - 1)) * f);
			if(sqrt(fabs(sliderX - x) * fabs(sliderX - x)) < minDist){
				index = f;
				minDist = sqrt(fabs(sliderX - x) * fabs(sliderX - x));
			}
		}
		Topl_Sampler_UI::setState(index);
	}
#endif
};


struct Topl_Sampler_Layout : public Topl_Sampler_UI {
#ifdef TOPL_ENABLE_TEXTURES
#if RASTERON_ENABLE_FONT
	Topl_Sampler_Layout(SIDE_Type side, Rasteron_Text text, Rasteron_Image* image, unsigned bkColor) : Topl_Sampler_UI(MENU_Medium){ 
		setLayout(side, text, image, bkColor);
		Topl_Sampler_UI::setState(MENU_None);
	}

	Topl_Sampler_Layout(enum MENU_Size size, SIDE_Type side, Rasteron_Text text, Rasteron_Image* image, unsigned bkColor) : Topl_Sampler_UI(size){ 
		setLayout(side, text, image, bkColor);
		Topl_Sampler_UI::setState(MENU_None);
	}

	void setLayout(SIDE_Type side, Rasteron_Text text, Rasteron_Image* image, unsigned bkColor){
		Rasteron_Image* textImg = textImgOp(&text, (unsigned)size); // TODO: Get from menu size
		Rasteron_Image* backgroundImg;
		Rasteron_Image* insertImgs[2];
		if(side != SIDE_Left && side != SIDE_Right){
			queue = RASTERON_QUEUE_ALLOC("item", RASTERON_SIZE((unsigned)size + textImg->height + image->height, (unsigned)size + image->width ), 4);
			backgroundImg = solidImgOp({ (unsigned)size + textImg->height + image->height, (unsigned)size + image->width }, bkColor);
			insertImgs[0] = insertImgOp(image, backgroundImg, 0.0, 0.0);
			insertImgs[1] = insertImgOp(textImg, insertImgs[0], 0.0, (side == SIDE_Top)? 0.9 : -0.9);
		} else {
			queue = RASTERON_QUEUE_ALLOC("item", RASTERON_SIZE((unsigned)size + image->height, (unsigned)size + textImg->width + image->width ), 4);
			backgroundImg = solidImgOp({ (unsigned)size + image->height, (unsigned)size + textImg->width + image->width }, bkColor);
			insertImgs[0] = insertImgOp(image, backgroundImg, (side == SIDE_Left)? 0.9 : -0.9, 0.0);
			insertImgs[1] = insertImgOp(textImg, insertImgs[0], (side == SIDE_Left)? -0.9 : 0.9, 0.0);
		}
		for(unsigned b = 0; b < 4; b++) queue_addImg(queue, insertImgs[1], b);
		// TODO: Modify images to correspond to 4 menu states

		RASTERON_DEALLOC(backgroundImg);
		RASTERON_DEALLOC(textImg);
		RASTERON_DEALLOC(insertImgs[0]); 
		RASTERON_DEALLOC(insertImgs[1]);
	}
#endif
#endif
};
