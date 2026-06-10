#pragma once

#include <memory>
#include <vector>

#include "sysexRemoteControl.h"
#include "state.h"

#include "synthLib/device.h"
#include "synthLib/midiBufferParser.h"

namespace psxLib
{
	class Device : public synthLib::Device
	{
	public:
		Device(const synthLib::DeviceCreateParams& _params);

		Device() = delete;
		Device(const Device&) = delete;
		Device& operator=(const Device&) = delete;
		Device(Device&&) = delete;
		Device& operator=(Device&&) = delete;

		~Device() override;

		float getSamplerate() const override;
		bool isValid() const override;
		bool getState(std::vector<uint8_t>& _state, synthLib::StateType _type) override;
		bool setState(const std::vector<uint8_t>& _state, synthLib::StateType _type) override;
		uint32_t getChannelCountIn() override;
		uint32_t getChannelCountOut() override;
		bool setDspClockPercent(uint32_t _percent) override;
		uint32_t getDspClockPercent() const override;
		uint64_t getDspClockHz() const override;

	protected:
		void readMidiOut(std::vector<synthLib::SMidiEvent>& _midiOut) override;
		void processAudio(const synthLib::TAudioInputs& _inputs, const synthLib::TAudioOutputs& _outputs, size_t _samples) override;
		bool sendMidi(const synthLib::SMidiEvent& _ev, std::vector<synthLib::SMidiEvent>& _response) override;

	private:
		// Push F0 7D SetParam messages for the mixer parameters Balance and Volume
		// into m_midiOut so the host's JUCE parameters can mirror the device's
		// current state. Called from the constructor and from setState.
		void emitPluginOnlyParameters();

		uint16_t m_downButtons = 0;

        float phase = 0.0f;

		SysexRemoteControl m_sysexRemote;
		std::vector<synthLib::SMidiEvent> m_midiOut;

		// Assembles raw bytes coming out of the V55 firmware's UART into MIDI events that
		// the host can consume.
		synthLib::MidiBufferParser m_v55MidiOutParser{synthLib::MidiEventSource::Device};

		State state;
	};
}
