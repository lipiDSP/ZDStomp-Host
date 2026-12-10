NAME = ZDStompHost
NAM_DIR = third_party/NeuralAmpModelerCore
NAM_SRCS = $(NAM_DIR)/NAM/activations.cpp $(NAM_DIR)/NAM/container.cpp $(NAM_DIR)/NAM/conv1d.cpp $(NAM_DIR)/NAM/convnet.cpp $(NAM_DIR)/NAM/dsp.cpp $(NAM_DIR)/NAM/get_dsp.cpp $(NAM_DIR)/NAM/linear.cpp $(NAM_DIR)/NAM/lstm.cpp $(NAM_DIR)/NAM/nam_file.cpp $(NAM_DIR)/NAM/ring_buffer.cpp $(NAM_DIR)/NAM/sequential.cpp $(NAM_DIR)/NAM/util.cpp $(NAM_DIR)/NAM/wav.cpp $(NAM_DIR)/NAM/wavenet/a2_fast.cpp $(NAM_DIR)/NAM/wavenet/model.cpp $(NAM_DIR)/NAM/wavenet/slimmable.cpp $(NAM_DIR)/Dependencies/AudioDSPTools/dsp/dsp.cpp $(NAM_DIR)/Dependencies/AudioDSPTools/dsp/ImpulseResponse.cpp $(NAM_DIR)/Dependencies/AudioDSPTools/dsp/NoiseGate.cpp $(NAM_DIR)/Dependencies/AudioDSPTools/dsp/RecursiveLinearFilter.cpp $(NAM_DIR)/Dependencies/AudioDSPTools/dsp/wav.cpp

FILES_DSP = ZoomMultiStompPlugin.cpp $(NAM_SRCS)
FILES_UI = ZoomMultiStompGUI.cpp

LDFLAGS += -static -static-libgcc -static-libstdc++
include ../DPF/Makefile.plugins.mk

BUILD_CXX_FLAGS += -std=c++17 -O2 -DNAM_SAMPLE_FLOAT -I$(NAM_DIR)/NAM -I$(NAM_DIR)/Dependencies/eigen -I$(NAM_DIR)/Dependencies/nlohmann -I$(NAM_DIR)/Dependencies/AudioDSPTools -I$(NAM_DIR)/Dependencies/AudioDSPTools/dsp/ResamplingContainer
