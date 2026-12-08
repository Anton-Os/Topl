#ifndef TOPL_SCENE_H

#include <map>

#include "support_def.h"

#include "IO.hpp"
#include "Timer.hpp"

#include "Controls.hpp" // must precede Geo_Actor.hpp, Geometron adds the picking callback to actors once CONTROLS_H is defined
#include "Geo_Actor.hpp"
// #include "Geo_Construct.hpp"

#include "samplers/Topl_Sampler_2D.h"
#include "samplers/Topl_Sampler_UI.h"

#ifdef TOPL_ENABLE_PHYSICS
#include "RigidBody.h" // from Geometron/support
#include "Joint.h"
#endif

#include "Topl_Camera.hpp"

// Scene

class Topl_Scene {
public:
	Topl_Scene() { } // Empty Constructor
	Topl_Scene(Topl_Camera* cam){ camera = cam; } // Camera Constuctor
	Topl_Scene(std::initializer_list<Geo_Actor*> actors){ for(auto a = actors.begin(); a != actors.end(); a++) addGeometry(*a); } // Actors Constuctor
	Topl_Scene(Topl_Camera* cam, std::initializer_list<Geo_Actor*> actors){ // Camera dnd Actors Constructor
		camera = cam;
		for(auto a = actors.begin(); a != actors.end(); a++) addGeometry(*a);
	}
	/* Topl_Scene(std::initializer_list<Geo_Construct*> constructs){ // Constructs Constuctor
		for(auto c = constructs.begin(); c != constructs.end(); c++) (*c)->configure(this);
		_ticker.reset();
	} */
	// Topl_Scene(const std::string& filePath) { loadFromFile(filePath); } // File Load Constructor
	~Topl_Scene() {}

	// Basic Operations
	void addGeometry(Geo_Actor* actor); // add geometry
	void addGeometry(const std::string& name, Geo_Actor* actor); // add named geometry
#ifdef TOPL_ENABLE_TEXTURES
	void addTexture(const std::string& name, const Topl_Sampler_2D* image);
	void addTexture(const Topl_Sampler_2D* image){ for(auto t = _geoActors.begin(); t != _geoActors.end(); t++) addTexture((*t)->getName(), image); }
	void addArrayTex(const std::string& name, const Topl_Sampler_Array* arrayTex);
	void addVolumeTex(const std::string& name, const Topl_Sampler_3D* volumeTex);
	void addVolumeTex(const Topl_Sampler_3D* volumeTex){ for(auto t = _geoActors.begin(); t != _geoActors.end(); t++) addVolumeTex((*t)->getName(), volumeTex); }
#endif
	unsigned getActorCount() const { return _geoActors.size(); }
	Geo_Actor* getPickActor(unsigned color);
	actor_cptr getGeoActor(unsigned index) const; // access to geometry by index
	actor_cptr getGeoActor(const std::string& name) const; // access to geometry by name
	// unsigned getLightCount() const { return _lights.size(); }
	// light_cptr getLight(unsigned index) const; // access to light source by index
	bool getIsTextured() const { return _isTextured; }
#ifdef TOPL_ENABLE_TEXTURES
	const Topl_Sampler_2D* getTexture(const std::string& name) const;
	const Topl_Sampler_Array* getArrayTex(const std::string& name) const;
	const Topl_Sampler_3D* getVolumeTex(const std::string& name) const;
#endif
	void removeActor(const std::string& name);

	// Dynaimc Operations
#ifdef TOPL_ENABLE_PHYSICS
	void resolvePhysics(FORCE_Type type); // iterates through all physics objects and applies forces 
	void resolvePhysics(){ resolvePhysics(FORCE_Directional); }
	void addForce(const std::string& name, const Vec3f& vec);
	void addForces(const std::string& name, const Vec3f& posVec, const Vec3f& angleVec, const Vec3f& sizeVec);
	void addPhysics(const std::string& name, RigidBody* physActor);
	void addLink(Joint* connector, const std::string& name1, const std::string& name2); // links 2 named geometry actors
	void addAnchor(Joint* connector, const std::string& name, const Vec3f* pos); // anchors target named geometry object
	void remConnector(const std::string& targetActor); // breaks all connectors associated with named geometry
#endif
	Topl_Camera* camera = &_defaultCamera;
	const std::string texImgPaths[MAX_TEX_BINDINGS] = {
		std::string(IMAGES_DIR) + "Background-Grid.png", std::string(IMAGES_DIR) + "Background-Pins.png", 
		std::string(IMAGES_DIR) + "Background-Trigs.png", std::string(IMAGES_DIR) + "Background-Frame.png", 
		std::string(IMAGES_DIR) + "Background-Draw.png", std::string(IMAGES_DIR) + "Background-Squared.png",
		std::string(IMAGES_DIR) + "Background-Circular.png", std::string(IMAGES_DIR) + "Background-Action.bmp"
	};
private:
	std::vector<Geo_Actor*> _geoActors; // stores all geometries
	std::map<Geo_Actor*, pickerCallback> _pickerCallbackMap;
#ifdef TOPL_ENABLE_PHYSICS
	std::vector<LinkedItems> _linkedItems; // stores linked actors and connectors
	std::vector<AnchoredItems> _anchoredItems; // stores anchored actors and connectors
	std::map<Geo_Actor*, RigidBody*> _physicsMap; // associates geometry to a physics structure
    // std::thread _phys_thread;
#endif
	bool _isTextured = false; // sets to true on texture operations
#ifdef TOPL_ENABLE_TEXTURES
	Topl_Sampler_2D _textures[MAX_TEX_BINDINGS] = { 
		// Topl_Sampler_File(texImgPaths[0]), Topl_Sampler_File(texImgPaths[1]), Topl_Sampler_File(texImgPaths[2]), Topl_Sampler_File(texImgPaths[3]), 
		// Topl_Sampler_File(texImgPaths[4]), Topl_Sampler_File(texImgPaths[5]), Topl_Sampler_File(texImgPaths[6]), Topl_Sampler_File(texImgPaths[7]),
		Topl_Sampler_Color(RAND_COLOR()), Topl_Sampler_Color(RAND_COLOR()), Topl_Sampler_Color(RAND_COLOR()), Topl_Sampler_Color(RAND_COLOR()),
		Topl_Sampler_Color(RAND_COLOR()), Topl_Sampler_Color(RAND_COLOR()), Topl_Sampler_Color(RAND_COLOR()), Topl_Sampler_Color(RAND_COLOR())
	};
	std::map<Geo_Actor*, const Topl_Sampler_2D*> _textureMap; // associates geometry actor to single texture // TODO: Reverse order
	std::map<Geo_Actor*, const Topl_Sampler_Array*> _arrayTexMap; // associates geometry actor to multiple 2D textures // TODO: Reverse order
	std::map<Geo_Actor*, const Topl_Sampler_3D*> _volumeTexMap; // associates geometry actor to volumeTextric texture // TODO: Reverse order
#endif
	Topl_Camera _defaultCamera;
	Timer_Persist _ticker; // used for internal updates
};

typedef const Topl_Scene* scene_cptr;


#define TOPL_SCENE_H
#endif
