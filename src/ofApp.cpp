#include "ofApp.h"

#include <cmath>
#include <filesystem>
#include <string>

namespace {
constexpr int oscPort = 8001;
}
namespace fs = std::filesystem;

//--------------------------------------------------------------
void ofApp::setup() {
	if (!oscReceiver.setup(oscPort)) {
		ofLogError("ofApp::setup") << "Failed to listen for OSC on port " << oscPort;
	}

	std::cout << "Listening for OSC messages on port " << oscPort << std::endl;

	layerA.allocate(1280, 720, GL_RGBA);
	layerB.allocate(1280, 720, GL_RGBA);
}

//--------------------------------------------------------------
bool ofApp::loadShader(const std::string & fragPath, int targetFb) {
	const fs::path path(fragPath);
	if (!path.is_absolute()) {
		ofLogError("ofApp::loadShader") << "Expected an absolute path to a shader .frag/.fs file: " << fragPath;
		return false;
	}
	if (!fs::exists(path)) {
		ofLogError("ofApp::loadShader") << "Shader file does not exist: " << path.string();
		return false;
	}

	ofFbo * layers[] = { &layerA, &layerB };
	ofxISFScene * scenes[] = { &sceneA, &sceneB };
	if (targetFb < 0 || targetFb >= 2) {
		ofLogError("ofApp::loadShader") << "Invalid framebuffer: " << targetFb;
		return false;
	}

	int w = static_cast<int>(layers[targetFb]->getWidth());
	int h = static_cast<int>(layers[targetFb]->getHeight());

	scenes[targetFb]->setup(path.string(), w, h);
	videoPlayers[targetFb].close();
	sceneLoaded[targetFb] = true;
	sceneDrawing[targetFb] = false;
	ofLogNotice("ofApp::loadShader") << "Loaded ISF shader " << path.string() << " on fb" << targetFb;
	return true;
}

//--------------------------------------------------------------
bool ofApp::loadVideo(const std::string & videoPath, int targetFb) {
	const fs::path path(videoPath);
	if (!path.is_absolute() || !fs::exists(path)) {
		ofLogError("ofApp::loadVideo") << "Invalid video path: " << videoPath;
		return false;
	}
	if (targetFb < 0 || targetFb >= 2) {
		ofLogError("ofApp::loadVideo") << "Invalid framebuffer: " << targetFb;
		return false;
	}

	auto & video = videoPlayers[targetFb];

	// Replacing a video unloads the previous one, even if loading fails.
	video.close();
	sceneLoaded[targetFb] = false;
	sceneDrawing[targetFb] = false;

	if (!video.load(path.string())) {
		ofLogError("ofApp::loadVideo") << "Could not load video: " << videoPath;
		return false;
	}

	video.setLoopState(OF_LOOP_NORMAL);
	video.play();
	ofLogNotice("ofApp::loadVideo") << "Loaded video " << path.string() << " on fb" << targetFb;
	return true;
}


//--------------------------------------------------------------
void ofApp::update() {
	ofxISFScene * scenes[] = { &sceneA, &sceneB };

	while (oscReceiver.hasWaitingMessages()) {
		ofxOscMessage message;
		if (!oscReceiver.getNextMessage(message)) {
			continue;
		}

		const auto address = message.getAddress();

		// 1. Select active framebuffer layer
		if (address == "/fb0") {
			selectedFb = 0;
			continue;
		}
		if (address == "/fb1") {
			selectedFb = 1;
			continue;
		}

		// 3. Parse target layer and ISF parameter name from the OSC address
		int targetFb = selectedFb;
		std::string paramName;

		if (address.rfind("/fb0/", 0) == 0) {
			targetFb = 0;
			paramName = address.substr(5);
		} else if (address.rfind("/fb1/", 0) == 0) {
			targetFb = 1;
			paramName = address.substr(5);
		} else if (address.size() > 1 && address[0] == '/') {
			paramName = address.substr(1);
		} else {
			continue;
		}

		if (address == "/fb0/shader" || address == "/fb1/shader") {
			if (message.getNumArgs() != 1 || message.getArgType(0) != OFXOSC_TYPE_STRING) {
				ofLogWarning("ofApp::update") << "Expected one string argument for /shader";
				continue;
			}
			if (message.getArgAsString(0) == "reset") {
				if (sceneLoaded[targetFb]) {
					sceneLoaded[targetFb] = false;
					sceneDrawing[targetFb] = false;
				}
				ofLogNotice("ofApp::update") << "Reset shader on fb" << targetFb;
				continue;
			}
			loadShader(message.getArgAsString(0), targetFb);
			continue;
		}

		if (address == "/fb0/video" || address == "/fb1/video") {
			if (message.getNumArgs() != 1 || message.getArgType(0) != OFXOSC_TYPE_STRING) {
				ofLogWarning("ofApp::update") << "Expected one string argument for /video";
				continue;
			}
			if (message.getArgAsString(0) == "reset") {
				if (videoPlayers[targetFb].isLoaded()) {
					videoPlayers[targetFb].close();
					sceneDrawing[targetFb] = false;
				}
				ofLogNotice("ofApp::update") << "Reset video on fb" << targetFb;
				continue;
			}
			loadVideo(message.getArgAsString(0), targetFb);
			continue;
		}

		if (address == "/fb0/view" || address == "/fb1/view") {
			if (message.getNumArgs() != 1
				|| (message.getArgType(0) != OFXOSC_TYPE_INT32 && message.getArgType(0) != OFXOSC_TYPE_FLOAT)) {
				ofLogWarning("ofApp::update") << "Expected one numeric argument (0 or 1) for " << address;
				continue;
			}
			const float view = message.getArgType(0) == OFXOSC_TYPE_INT32
				? static_cast<float>(message.getArgAsInt32(0))
				: message.getArgAsFloat(0);
			if (view != 0.0f && view != 1.0f) {
				ofLogWarning("ofApp::update") << "Expected 0 or 1 for " << address;
				continue;
			}
			if (view == 1.0f && !sceneLoaded[targetFb] && !videoPlayers[targetFb].isLoaded()) {
				ofLogWarning("ofApp::update") << "No shader or video loaded on fb" << targetFb;
				continue;
			}
			sceneDrawing[targetFb] = view == 1.0f;
			continue;
		}

		if (paramName.empty() || targetFb < 0 || targetFb >= 2 || !sceneLoaded[targetFb]) {
			continue;
		}

		auto * targetScene = scenes[targetFb];
		const int numArgs = message.getNumArgs();

		// 4. Pass the incoming OSC argument(s) directly to the matching ISF input
		if (numArgs == 1) {
			const auto type = message.getArgType(0);
			if (type == OFXOSC_TYPE_FLOAT) {
				const float val = message.getArgAsFloat(0);
				if (std::isfinite(val)) {
					targetScene->setInput(paramName, val);
				}
			} else if (type == OFXOSC_TYPE_INT32) {
				const int32_t val = message.getArgAsInt32(0);
				targetScene->setInput(paramName, static_cast<long>(val));
				targetScene->setInput(paramName, static_cast<float>(val));
			} else if (type == OFXOSC_TYPE_TRUE || type == OFXOSC_TYPE_FALSE) {
				targetScene->setInput(paramName, message.getArgAsBool(0));
			}
		} else if (numArgs == 2 && message.getArgType(0) == OFXOSC_TYPE_FLOAT && message.getArgType(1) == OFXOSC_TYPE_FLOAT) {
			targetScene->setInput(paramName, ofVec2f(message.getArgAsFloat(0), message.getArgAsFloat(1)));
		} else if (numArgs == 4 && message.getArgType(0) == OFXOSC_TYPE_FLOAT) {
			targetScene->setInput(paramName, ofFloatColor(message.getArgAsFloat(0), message.getArgAsFloat(1), message.getArgAsFloat(2), message.getArgAsFloat(3)));
		}
	}

	for (auto & video : videoPlayers) {
		if (video.isLoaded()) {
			video.update();
		}
	}
}

//--------------------------------------------------------------
void ofApp::draw() {
	ofFbo * layers[] = { &layerA, &layerB };
	ofxISFScene * scenes[] = { &sceneA, &sceneB };

	// 1. Render each ISF scene to its own internal texture FIRST
	for (size_t i = 0; i < 2; ++i) {
		if (sceneLoaded[i] && sceneDrawing[i]) {
			scenes[i]->update();
		}
	}

	// 2. Draw each rendered scene into its corresponding ofFbo
	ofPushStyle();
	ofDisableAlphaBlending();
	for (size_t i = 0; i < 2; ++i) {
		layers[i]->begin();
		ofClear(0, 0, 0, 0);
		if (sceneDrawing[i]) {
			ofSetColor(255);
			if (videoPlayers[i].isLoaded()) {
				// Populate native texture planes before ofVideoPlayer::draw checks initialization.
				const auto & planes = videoPlayers[i].getTexturePlanes();
				if (!planes.empty() && planes[0].isAllocated()) {
					videoPlayers[i].draw(0, 0, layers[i]->getWidth(), layers[i]->getHeight());
				}
			} else if (sceneLoaded[i]) {
				scenes[i]->draw(0, 0);
			}
		}
		layers[i]->end();
	}

	// 3. Composite the two FBO layers to the screen
	ofBackground(0);
	ofEnableAlphaBlending();
	ofSetColor(255);
	for (auto * layer : layers) {
		layer->draw(0, 0);
	}
	ofPopStyle();
}

//--------------------------------------------------------------
void ofApp::windowResized(int w, int h) {
	if (w > 0 && h > 0) {
		layerA.allocate(w, h, GL_RGBA);
		layerB.allocate(w, h, GL_RGBA);
	}
}

//--------------------------------------------------------------
void ofApp::keyPressed(int key) { }
void ofApp::keyReleased(int key) { }
void ofApp::mouseMoved(int x, int y) { }
void ofApp::mouseDragged(int x, int y, int button) { }
void ofApp::mousePressed(int x, int y, int button) { }
void ofApp::mouseReleased(int x, int y, int button) { }
void ofApp::mouseEntered(int x, int y) { }
void ofApp::mouseExited(int x, int y) { }
void ofApp::gotMessage(ofMessage msg) { }
void ofApp::dragEvent(ofDragInfo dragInfo) { }
