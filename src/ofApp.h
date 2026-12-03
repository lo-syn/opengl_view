#pragma once

#include "ofMain.h"
#include "ofxOsc.h"
#include <array>
#include <memory>
#include <string>
#include "ofxISFScene.h"


class ofApp : public ofBaseApp {
public:
	void setup();
	void update();
	void draw();
	ofFbo layerA;
	ofFbo layerB;

	void keyPressed(int key);
	void keyReleased(int key);
	void mouseMoved(int x, int y);
	void mouseDragged(int x, int y, int button);
	void mousePressed(int x, int y, int button);
	void mouseReleased(int x, int y, int button);
	void mouseEntered(int x, int y);
	void mouseExited(int x, int y);
	void windowResized(int w, int h);
	void dragEvent(ofDragInfo dragInfo);
	void gotMessage(ofMessage msg);

	ofxOscReceiver oscReceiver;
	ofxISFScene sceneA;
	ofxISFScene sceneB;
	std::array<bool, 2> sceneLoaded = { false, false };
	std::array<bool, 2> sceneDrawing = { false, false };
	std::array<ofVideoPlayer, 2> videoPlayers;
	ofxISFScene effectSceneA;
	ofxISFScene effectSceneB;
	std::array<bool, 2> effectLoaded = { false, false };
	std::unique_ptr<ofxISFScene> mixScene;
	std::array<std::string, 2> mixImageInputs;

	struct ParamInfo {
		std::string name;
		VVISF::ISFValType type;
		float minVal = 0.0f;
		float maxVal = 1.0f;
	};
	std::array<std::vector<ParamInfo>, 3> sceneParams;
	float shaderX0 = 0.1f;
	float shaderX1 = 0.1f;
	float shaderX2 = 0.1f;
	float shaderX3 = 0.1f;
	int selectedFb = 0;

	bool loadShader(const std::string & fragPath, int targetFb);
	bool loadVideo(const std::string & videoPath, int targetFb);
	bool loadEffectShader(const std::string & fragPath, int targetFb);
	bool loadMixShader(const std::string & fragPath);
};
