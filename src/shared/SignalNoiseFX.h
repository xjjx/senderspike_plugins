//------------------------------------------------------------------------------------
//
//	file:		sn_vsti.h
//
//	purpose:	Signal Noise VST 2.4 plugin interface
//
//	authors:	2019 - 2026 Oto Spál
//				2026 - 2027 Paweł ,Xj' Piątek
//
//------------------------------------------------------------------------------------

#pragma once

#include <vector>
#include <juce_audio_processors/juce_audio_processors.h>

enum class ParamType
{
	Normalized,	// legacy 0..1
	Decibel,	// linear gain in dB
	Hertz,		// linear frequency in Hz
	Bandwidth,	// linear in oct
	Ratio,
	Percent,
	Cubic,
	Choice		// generic stepped parameter (EQ frequencies, etc)
};

struct ParamDesc
{
	ParamType type;		// type of parameter
	const char* id;		// unique host/preset ID
	const char* name;	// display name
	const char* unit;	// "dB", "ms", "", etc

	// only for continuous params
	float minValue = 0.0f;
	float maxValue = 1.0f;

	float defaultValue = 0.0f;
	std::vector<const char*> choiceLabels{};	// non-empty -> choice param

	float normToCubic(float normalized) const {
		float x3 = normalized * normalized * normalized;
		return minValue + ((maxValue - minValue) * x3);
	}

	float cubicToNorm(float cubic) const {
		float norm = std::cbrt((cubic - minValue) / (maxValue - minValue));
		return juce::jlimit(0.0f, 1.0f, norm);
	}
};

//------------------------------------------------------------------------------------
class SignalNoiseFX
	: public juce::AudioProcessor,
	  public juce::AudioProcessorValueTreeState::Listener
{
public:
	SignalNoiseFX(
		juce::AudioProcessorValueTreeState::ParameterLayout layout, const ParamDesc* params, int numParams)
		: AudioProcessor(
			BusesProperties()
				.withInput	("Input",  juce::AudioChannelSet::stereo(), true)
				.withOutput ("Output", juce::AudioChannelSet::stereo(), true)
		  ),
		  mParams(params),
		  mNumParams(numParams),
		  parameters(*this, nullptr, "PARAMS", std::move(layout))
	{
		mRaw.reserve (static_cast<size_t> (numParams));
		mObj.reserve (static_cast<size_t> (numParams));

		for (int i = 0; i < numParams; ++i)
		{
			mRaw.push_back (parameters.getRawParameterValue (params[i].id));
			mObj.push_back (parameters.getParameter (params[i].id));
			jassert (mRaw.back() != nullptr && mObj.back() != nullptr);
		}
	}

	~SignalNoiseFX() override = default;

	// AudioProcessor boilerplate
	bool acceptsMidi() const override { return false; }
	bool producesMidi() const override { return false; }
	double getTailLengthSeconds() const override { return 0.0; }
	bool supportsDoublePrecisionProcessing() const override { return true; }

	int getNumPrograms() override { return 1; }
	int getCurrentProgram() override { return 0; }
	void setCurrentProgram(int) override {}
	const juce::String getProgramName(int) override { return {}; }
	void changeProgramName(int, const juce::String&) override {}

	bool hasEditor() const override { return false; }

	void releaseResources() override {}

	const juce::AudioProcessorValueTreeState& getParameters() const { return parameters; }
	juce::AudioProcessorValueTreeState& getParameters() { return parameters; }

	bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

	void getStateInformation(juce::MemoryBlock& destData) override;
	void setStateInformation(const void* data, int sizeInBytes) override;

	int paramIdToIndex (const juce::String& id)
	{
		for (int i = 0; i < mNumParams; ++i)
			if (id == mParams[i].id)
				return i;

		return -1;
	}

    inline float getParamValue (int idx) const noexcept
    {
        return mRaw[(size_t) idx]->load (std::memory_order_relaxed);
    }

    inline float getParamNorm (int idx) const noexcept
    {
        return mObj[(size_t) idx]->getValue();
    }

    inline int getParamChoice (int idx) const noexcept
    {
        return static_cast<int> (getParamValue (idx));
    }

protected:
    const ParamDesc* mParams;
    int mNumParams;
	double sampleRate = 44100.0;
	juce::AudioProcessorValueTreeState parameters;

	juce::AudioProcessorValueTreeState::ParameterLayout
	createLayout(const ParamDesc* paramArray, int numParams);

private:
    std::vector<std::atomic<float>*>         mRaw;   // plain (denormalised) values
    std::vector<juce::RangedAudioParameter*> mObj;   // for normalised values
};
