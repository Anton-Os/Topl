#ifndef TOPL_SAMPLER_H

#include <string>
#include <thread>

#include "support_def.h"

#define SAMPLER_HEIGHT 1300 // 1024
#define SAMPLER_WIDTH 1300 // 1024

// typedef Rasteron_Image* (*imageCallback)();

enum TEX_Frmt { TEX_2D, TEX_3D };
enum TEX_Mode { TEX_Wrap, TEX_Mirror, TEX_Clamp };

struct Topl_Sampler_Target { // Refresh State
    Topl_Sampler_Target(TEX_Frmt f){ 
		format = f;
#ifdef TOPL_ENABLE_TEXTURES
		_invertImage = INVERT_IMG_TRUE; // Imaging Initialization
#endif
	}

	char** tag; // must update when out of date
	TEX_Mode mode = TEX_Wrap;
protected:
#ifdef TOPL_ENABLE_TEXTURES
    ~Topl_Sampler_Target(){ cleanup(); }
	virtual void cleanup(){ /* puts("Img destroyed"); */ }
#endif
	TEX_Frmt format;
};

// Base Image wrapper around Rasteron_Image

struct Topl_Sampler_2D : public Topl_Sampler_Target {
    Topl_Sampler_2D() : Topl_Sampler_Target(TEX_2D){} // Empty Constructor
	// Topl_Sampler_2D(const char* name, unsigned width, unsigned height) : Topl_Sampler_Target(TEX_2D){}
#ifdef TOPL_ENABLE_TEXTURES // required library for loading images
    Topl_Sampler_2D(Rasteron_Image* refImage) : Topl_Sampler_Target(TEX_2D){
		setImage(refImage);
		RASTERON_DEALLOC(refImage);
	} // Custom Constructor
    // ~Topl_Sampler_2D(){ cleanup(); }

    void setImage(ref_image_t refImage){
		cleanup();
        if(image != NULL) std::thread([this](ref_image_t r){ image = copyImgOp(r); }, refImage);
		else image = copyImgOp(refImage);
		tag = &image->name;
    }
	void putImg(Rasteron_Image* targetImg){
		cleanup();
		image = targetImg;
		// writeFileImageRaw_bmp(targetImg->name, targetImg->height, targetImg->width, targetImg->data); // test
		tag = &image->name;
	}

    Rasteron_Image* getImage() const { return image; }

	void addBorder(double size, unsigned color){
		for(unsigned p = 0; p < image->height * image->width; p++){
			double x = (1.0 / (double)image->width) * (p % image->width);
            double y = (1.0 / (double)image->height) * (p / image->width);
			if(x > 1.0 - size || x < size || y > 1.0 - size || y < size) *(image->data + p) = color;
		}
	}
protected:
	ImageSize getImgSize(){ return ImageSize({ SAMPLER_HEIGHT, SAMPLER_WIDTH }); }
	
	void cleanup() override {
		if (image != NULL) {
			RASTERON_DEALLOC(image);
			image = NULL; // reset
		}
	}

    Rasteron_Image* image = solidImgOp(getImgSize(), 0xFFEEEEEE);
#endif
};

// TODO: Create Extended Image types for Noise, Tiles, Etc...

// Array texture based on multiple layers

#define DEFAULT_TEX_BINDING 0 // for base texture
#define MAX_TEX_BINDINGS 8 // matches LAYER_Property enumeration

/* enum LAYER_Property { LAYER_Albedo = 0, LAYER_Height = 1, LAYER_Roughness = 2, LAYER_Opacity = 3, LAYER_Enviornment = 4, LAYER_Shadow = 5, LAYER_Illumination = 6, LAYER_Testing = 7, }; */

struct Topl_Sampler_Array : public Topl_Sampler_2D {
#ifndef TOPL_ENABLE_TEXTURES
    Topl_Sampler_Array() : Topl_Sampler_2D(){}
#else
    Topl_Sampler_Array() : Topl_Sampler_2D(){ queue = RASTERON_QUEUE_ALLOC("arrayTex", RASTERON_SIZE(SAMPLER_HEIGHT, SAMPLER_WIDTH), 8); }
    Topl_Sampler_Array(unsigned short count) : Topl_Sampler_2D(){ queue = RASTERON_QUEUE_ALLOC("arrayTex", RASTERON_SIZE(SAMPLER_HEIGHT, SAMPLER_WIDTH), count); }
    Topl_Sampler_Array(Rasteron_Queue* q) : Topl_Sampler_2D(){ queue = q; } // takes over a queue, nullptr when a subclass makes its own

	Rasteron_Image* getImage() const {
		RASTERON_DEALLOC(image);
		// image = copyImgOp(queue_getImg(queue, floor(sequence * queue->frameCount)));
		return image;
	}

    void setSeq(double s){ sequence = s; }
	void addFrame(ref_image_t refImg, unsigned f){ queue_addImg(queue, refImg, f); }

	Rasteron_Queue* getQueue() const { return queue; } // change this?
protected:
	Rasteron_Queue* queue;
private:
	void cleanup() override {
		if (queue != NULL) {
			RASTERON_QUEUE_DEALLOC(queue);
			queue = NULL; // reset
		}
	}

	double sequence = 0.0;
#endif
};

// Volume based on slices

#define SAMPLER_VOLUME_BACKGROUND 0xFFFFFFFF
#define SAMPLER_COLOR_QUEUE nullptr

struct Topl_Sampler_3D : public Topl_Sampler_Target {
    Topl_Sampler_3D() : Topl_Sampler_Target(TEX_3D), width(SAMPLER_WIDTH), height(SAMPLER_HEIGHT), depth(SAMPLER_WIDTH) {} // Empty Constructor
#ifdef TOPL_ENABLE_TEXTURES
    Topl_Sampler_3D(unsigned s) : width(s), height(s), depth(s), Topl_Sampler_Target(TEX_3D){ setData(SAMPLER_COLOR_QUEUE); } // Matching Lengths
    Topl_Sampler_3D(unsigned w, unsigned h, unsigned z) : width(w), height(h), depth(z), Topl_Sampler_Target(TEX_3D){ setData(SAMPLER_COLOR_QUEUE); } // Custom Lengths
    Topl_Sampler_3D(Rasteron_Queue* q) : width(queue_getImg(queue, 0)->width), height(queue_getImg(queue, 0)->height), depth(queue->frameCount), Topl_Sampler_Target(TEX_3D){
		assert(width == height);
		setData(q);
	}
	/* Topl_Sampler_3D(std::string directory) {} */ // TODO:: Load all images in directory and add to queue
	
	Rasteron_Image* getSlice(unsigned d) const { return (d < depth) ? queue_getImg(queue, d) : nullptr;}
    const Topl_Sampler_2D* getVolumeImg() const { return &volumeTexImg; }

	void addSlice(ref_image_t refImg, unsigned d){
		if (refImg->height == height && refImg->width == width) queue_addImg(queue, refImg, d);
        else return logMessage("Slice needs to match width and height, got " + std::to_string(refImg->height) + ", " + std::to_string(refImg->width) + " but expected " + std::to_string(height) + ", " + std::to_string(width)); // error

		// Updating data internally
		unsigned imgOffset = (width * depth) * d;
		for(unsigned p = 0; p < width * depth; p++) 
			*(volumeTexImg.getImage()->data + imgOffset + p) = *(refImg->data + p);
    }
	void setColors(unsigned color){ setColors(color, color_invert(color)); }
	void setColors(unsigned color1, unsigned color2){
		if(queue != nullptr) RASTERON_QUEUE_DEALLOC(queue);
		std::string texName = "volumeTex_" + std::to_string(color1) + "," + std::to_string(color2);
		queue = RASTERON_QUEUE_ALLOC(texName.c_str(), RASTERON_SIZE(height, width), depth);
		for(unsigned f = 0; f < depth; f++){
			Rasteron_Image* colorImg = solidImgOp({ width, height }, blend_colors(color1, color2, (1.0 / depth) * f));
			queue_addImg(queue, colorImg, f);
			RASTERON_DEALLOC(colorImg);
		}
		tag = &queue->prefix;
	}

	unsigned getWidth() const { return width; }
	unsigned getHeight() const { return height; }
	unsigned getDepth() const { return depth; }
private:
	void setData(Rasteron_Queue* q){
		if(q != SAMPLER_COLOR_QUEUE) queue = q; 
		// else setColors(RAND_COLOR());
		else setColors(SAMPLER_VOLUME_BACKGROUND);
		
		Rasteron_Image* compositeImg = RASTERON_ALLOC("composite", height, width * depth);
		for(unsigned p = 0; p < compositeImg->width * compositeImg->height; p++){
			Rasteron_Image* sliceImg = queue_getImg(queue, p / (width * depth));
			*(compositeImg->data + p) = *(sliceImg->data + (p % (width * depth)));
		}
		volumeTexImg.setImage(compositeImg);
		RASTERON_DEALLOC(compositeImg);
	}

	void cleanup() override {
		if (queue != NULL) {
			RASTERON_QUEUE_DEALLOC(queue);
			queue = NULL; // reset
		}
	}

    Topl_Sampler_2D volumeTexImg; // conversion from 3D texture into underlying queue
	Rasteron_Queue* queue = nullptr; // underlying queue
#endif
	const unsigned width, height, depth;
};

#define TOPL_SAMPLER_H
#endif