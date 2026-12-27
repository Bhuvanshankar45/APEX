CXX := clang++
CXXFLAGS := -std=c++20 -O2 -Wall -Wextra -Werror -ISource/VehicleGameplay

CORE_SRCS := \
	Source/VehicleGameplay/Vehicles/VehicleCatalog.cpp \
	Source/VehicleGameplay/Vehicles/VehicleProceduralMesh.cpp \
	Source/VehicleGameplay/VehicleCustomization/VehicleCustomization.cpp \
	Source/VehicleGameplay/VehiclePhysics/VehiclePhysicsSolver.cpp \
	Source/VehicleGameplay/VehicleControllers/VehicleInputProcessor.cpp \
	Source/VehicleGameplay/VehicleCameras/VehicleCameraSystem.cpp \
	Source/VehicleGameplay/VehicleAudio/VehicleAudioEngine.cpp \
	Source/VehicleGameplay/VehicleEffects/VehicleEffectsSystem.cpp \
	Source/VehicleGameplay/VehicleGarage/VehicleGarageSystem.cpp \
	Source/VehicleGameplay/VehicleUI/VehicleHUDModel.cpp \
	Source/VehicleGameplay/TestTrack/VehicleTestTrack.cpp \
	Source/VehicleGameplay/VehicleIntegration/VehicleNetworkSync.cpp \
	Source/VehicleGameplay/VehicleIntegration/VehicleControllerInstance.cpp

TEST_BIN := build/run_tests
SERVER_BIN := build/apex_server

.PHONY: all test server clean

all: $(TEST_BIN) $(SERVER_BIN)

$(TEST_BIN): $(CORE_SRCS) Tests/RunAllTests.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(CORE_SRCS) Tests/RunAllTests.cpp -o $(TEST_BIN)

$(SERVER_BIN): $(CORE_SRCS) WebHost/ApexLocalServer.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -pthread $(CORE_SRCS) WebHost/ApexLocalServer.cpp -o $(SERVER_BIN)

test: $(TEST_BIN)
	./$(TEST_BIN)

server: $(SERVER_BIN)
	./$(SERVER_BIN) --port 8080 --webdir WebHost

clean:
	rm -rf build
