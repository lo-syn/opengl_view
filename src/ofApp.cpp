#include "ofApp.h"

#include <cmath>
#include <filesystem>
#include <string>

namespace {
constexpr int oscPort = 8001;

void allocateLayer(ofFbo & layer, int width, int height) {
	ofFbo::Settings settings;
	settings.width = width;
	settings.height = height;
	settings.internalformat = GL_RGBA;
	// The GLFW ISF backend expects normalized coordinates for external textures.
	settings.textureTarget = GL_TEXTURE_2D;
	layer.allocate(settings);
}
}
namespace fs = std::filesystem;

//--------------------------------------------------------------
void ofApp::setup() {
	if (!oscReceiver.setup(oscPort)) {
		ofLogError("ofApp::setup") << "Failed to listen for OSC on port " << oscPort;
	}

	std::cout << "Listening for OSC messages on port " << oscPort << std::endl;

	allocateLayer(layerA, 1280, 720);
	allocateLayer(layerB, 1280, 720);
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
bool ofApp::loadEffectShader(const std::string & fragPath, int targetFb) {
	const fs::path path(fragPath);
	if (!path.is_absolute() || !fs::exists(path)) {
		ofLogError("ofApp::loadEffectShader") << "Invalid effect shader path: " << fragPath;
		return false;
	}
	if (targetFb < 0 || targetFb >= 2) {
		ofLogError("ofApp::loadEffectShader") << "Invalid framebuffer: " << targetFb;
		return false;
	}

	ofFbo * layers[] = { &layerA, &layerB };
	ofxISFScene * effects[] = { &effectSceneA, &effectSceneB };

	int w = static_cast<int>(layers[targetFb]->getWidth());
	int h = static_cast<int>(layers[targetFb]->getHeight());

	effects[targetFb]->setup(path.string(), w, h);
	effectLoaded[targetFb] = true;
	ofLogNotice("ofApp::loadEffectShader") << "Loaded ISF effect " << path.string() << " on fb" << targetFb;
	return true;
}

//--------------------------------------------------------------
bool ofApp::loadMixShader(const std::string & fragPath) {
	const fs::path path(fragPath);
	std::error_code error;
	if (!path.is_absolute() || !fs::is_regular_file(path, error)) {
		ofLogError("ofApp::loadMixShader") << "Invalid mixer shader path: " << fragPath
			<< (error ? " (" + error.message() + ")" : "");
		return false;
	}

	try {
		VVISF::ISFDoc document(path.string());
		const auto & images = document.imageInputs();
		if (images.size() != 2) {
			ofLogError("ofApp::loadMixShader") << "Expected exactly two image inputs in " << fragPath;
			return false;
		}
		std::array<std::string, 2> inputNames = { images[0]->name(), images[1]->name() };
		auto candidate = std::make_unique<ofxISFScene>();
		candidate->setup(path.string(), layerA.getWidth(), layerA.getHeight());
		mixScene = std::move(candidate);
		mixImageInputs = std::move(inputNames);
	} catch (const VVISF::ISFErr & error) {
		ofLogError("ofApp::loadMixShader") << "Could not load " << fragPath << ": "
			<< error.general << " - " << error.specific;
		return false;
	}
	sceneDrawing.fill(true);
	ofLogNotice("ofApp::loadMixShader") << "Loaded ISF mixer " << fragPath
		<< " (fb0 -> " << mixImageInputs[0] << ", fb1 -> " << mixImageInputs[1] << ")";
	return true;
}

//--------------------------------------------------------------
void ofApp::update() {
	ofxISFScene * scenes[] = { &sceneA, &sceneB };
	ofxISFScene * effectScenes[] = { &effectSceneA, &effectSceneB };

	while (oscReceiver.hasWaitingMessages()) {
		ofxOscMessage message;
		if (!oscReceiver.getNextMessage(message)) {
			continue;
		}

		const auto address = message.getAddress();

		if (address == "/mix/load") {
			if (message.getNumArgs() != 1 || message.getArgType(0) != OFXOSC_TYPE_STRING) {
				ofLogWarning("ofApp::update") << "Expected one string argument for /mix/load";
				continue;
			}
			if (message.getArgAsString(0) == "reset") {
				mixScene.reset();
				ofLogNotice("ofApp::update") << "Reset mixer shader";
			} else {
				loadMixShader(message.getArgAsString(0));
			}
			continue;
		}

		// 1. Select active framebuffer layer
		if (address == "/fb0") {
			selectedFb = 0;
			continue;
		}
		if (address == "/fb1") {
			selectedFb = 1;
			continue;
		}

		// Parse target layer and ISF parameter name from the OSC address
		int targetFb = selectedFb;
		std::string paramName;
		const bool mixInput = address.rfind("/mix/", 0) == 0;

		if (mixInput) {
			paramName = address.substr(5);
		} else if (address.rfind("/fb0/", 0) == 0) {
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

		if (address == "/fb0/effect_shader" || address == "/fb1/effect_shader" ) {
			if (message.getNumArgs() != 1 || message.getArgType(0) != OFXOSC_TYPE_STRING) {
				ofLogWarning("ofApp::update") << "Expected one string argument for /effect_shader";
				continue;
			}
			if (message.getArgAsString(0) == "reset") {
				effectLoaded[targetFb] = false;
				ofLogNotice("ofApp::update") << "Reset effect shader on fb" << targetFb;
				continue;
			}
			loadEffectShader(message.getArgAsString(0), targetFb);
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

		const bool effectInput = !mixInput && (paramName == "fx" || paramName.rfind("fx/", 0) == 0);
		if (effectInput) {
			paramName = paramName == "fx" ? "" : paramName.substr(3);
		}
		if (paramName.empty()) {
			ofLogWarning("ofApp::update") << "Expected an input name in OSC address " << address;
			continue;
		}
		if (mixInput && !mixScene) {
			ofLogWarning("ofApp::update") << "No mixer shader loaded for " << address;
			continue;
		}
		if (!mixInput && (effectInput ? !effectLoaded[targetFb] : !sceneLoaded[targetFb])) {
			ofLogWarning("ofApp::update") << "No " << (effectInput ? "effect" : "source")
				<< " shader loaded on fb" << targetFb << " for " << address;
			continue;
		}
		ofxISFScene * targetScene = mixInput ? mixScene.get()
			: (effectInput ? effectScenes[targetFb] : scenes[targetFb]);
		auto setInput = [&](const auto & value) {
			targetScene->setInput(paramName, value);
		};
		const int numArgs = message.getNumArgs();

		// 4. Pass the incoming OSC argument(s) directly to the matching ISF input
		if (numArgs == 1) {
			const auto type = message.getArgType(0);
			if (type == OFXOSC_TYPE_FLOAT) {
				const float val = message.getArgAsFloat(0);
				if (std::isfinite(val)) {
					setInput(val);
				}
			} else if (type == OFXOSC_TYPE_INT32) {
				const int32_t val = message.getArgAsInt32(0);
				setInput(static_cast<long>(val));
				setInput(static_cast<float>(val));
			} else if (type == OFXOSC_TYPE_TRUE || type == OFXOSC_TYPE_FALSE) {
				setInput(message.getArgAsBool(0));
			}
		} else if (numArgs == 2 && message.getArgType(0) == OFXOSC_TYPE_FLOAT && message.getArgType(1) == OFXOSC_TYPE_FLOAT) {
			setInput(ofVec2f(message.getArgAsFloat(0), message.getArgAsFloat(1)));
		} else if (numArgs == 4 && message.getArgType(0) == OFXOSC_TYPE_FLOAT) {
			setInput(ofFloatColor(message.getArgAsFloat(0), message.getArgAsFloat(1), message.getArgAsFloat(2), message.getArgAsFloat(3)));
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

	// 3. Route each drawing FBO through its effect shader's inputImage
	ofxISFScene * effects[] = { &effectSceneA, &effectSceneB };
	std::array<bool, 2> useEffect = { false, false };
	for (size_t i = 0; i < 2; ++i) {
		if (effectLoaded[i] && sceneDrawing[i]) {
			// Re-bind every frame: the FBO texture changes when the window is resized.
			effects[i]->setInput("inputImage", layers[i]->getTexture());
			effects[i]->update();
			useEffect[i] = true;
		}
	}

	// 4. Composite the two layers to the screen
	ofBackground(0);
	ofEnableAlphaBlending();
	ofSetColor(255);
	if (mixScene) {
		for (size_t i = 0; i < 2; ++i) {
			mixScene->setInput(mixImageInputs[i],
				useEffect[i] ? effects[i]->getTexture() : layers[i]->getTexture());
		}
		ofDisableAlphaBlending();
		mixScene->update();
		ofEnableAlphaBlending();
		mixScene->getTexture().draw(0, 0, layerA.getWidth(), layerA.getHeight());
	} else {
		for (size_t i = 0; i < 2; ++i) {
			if (useEffect[i]) {
				effects[i]->getTexture().draw(0, 0, layers[i]->getWidth(), layers[i]->getHeight());
			} else {
				layers[i]->draw(0, 0);
			}
		}
	}
	ofPopStyle();
}

//--------------------------------------------------------------
void ofApp::windowResized(int w, int h) {
	if (w > 0 && h > 0) {
		allocateLayer(layerA, w, h);
		allocateLayer(layerB, w, h);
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
