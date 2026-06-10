#include "psxController.h"

#include <cstring>

#include "psxPluginProcessor.h"
#include "psxLib/sysexRemoteControl.h"

#include "jucePluginLib/parameter.h"

namespace psxJucePlugin
{
	namespace
	{
		// Page 0 params are real device params whose index == device-specific
		// ParamNumber. Page 1 params are plugin-only (Balance, Volume, etc.) that
		// do not exist in firmware and ride the custom F0 7D SetParam transport.
		constexpr uint8_t g_paramPagePatch      = 0;
		constexpr uint8_t g_paramPagePluginOnly = 1;

		// Roland device ID. Each unit uses (Rx MIDI channel - 1) in 0x00..0x0F.
		// We default to 0 for now and will make this configurable once the system
		// parameter page is wired up.
		constexpr uint8_t g_deviceId = 0;

		const char* getParameterDescriptionsJson(psxLib::DeviceType _model)
		{
			switch (_model)
			{
			case psxLib::DeviceType::Srv: return "parameterDescriptions_srv330.json";
			case psxLib::DeviceType::Sde: return "parameterDescriptions_sde330.json";
			case psxLib::DeviceType::Sdx: return "parameterDescriptions_sdx330.json";
			default:                      return "";
			}
		}

		// Copy a srv330::Buffer (default allocator) into a pluginLib::SysEx
		// (polymorphic allocator when SYNTHLIB_USE_PMR_SYSEX is defined).
		pluginLib::SysEx toSysEx(const psxLib::srv330::Buffer& _src)
		{
			pluginLib::SysEx out;
			out.assign(_src.begin(), _src.end());
			return out;
		}
	}

	Controller::Controller(Processor& _p, const psxLib::DeviceType _model)
		: pluginLib::Controller(_p, getParameterDescriptionsJson(_model))
		, m_model(_model)
	{
		m_pendingProgram.fill(0xFF);

	    registerParams(_p, [](const uint8_t _part, const bool _isNonPartExclusive)
	    {
			if(_isNonPartExclusive)
				return juce::String();
			char temp[2] = {static_cast<char>('A' + _part),0};
		    return juce::String(temp);
	    });

		// Roland sysex bandwidth is limited and rapid knob movements (e.g. dragging in
		// the editor) can flood the firmware's MIDI input buffer — the SRV-330 then
		// shows "SysEx overflow" on the LCD. Cap each parameter to ~25 changes/sec
		// (same rate je8086 uses for the same reason).
		auto& params = getExposedParameters();
		for (const auto& it : params)
		{
			for (auto* p : it.second)
				p->setRateLimitMilliseconds(1000 / 25);
		}

		// Pull the firmware's current edit-buffer state into our JUCE parameters so the
		// editor reflects whatever's loaded right now. Once the patch manager handles
		// program changes by writing a program dump to the edit buffer, this same
		// request gets repeated after each dump to read the resulting state back.
		requestEditBuffer();

		// Mirror plugin-only parameter changes the device emits (Balance / Volume /
		// AlgorithmNumber / etc.) into the matching JUCE parameter. The device pushes
		// these on construction and after setState so the host learns its mixer state.
		m_paramChangedListener.set(m_sysexRemote.evParamChanged,
			[this](const uint8_t _page, const uint8_t _index, const int32_t _value)
		{
			const auto& params = findSynthParam(0, _page, _index);
			for (auto* p : params)
				p->setValueFromSynth(_value, pluginLib::Parameter::Origin::PresetChange);
		});

		Controller::onStateLoaded();
	}

	Controller::~Controller() = default;

	void Controller::RefreshTimer::timerCallback()
	{
		stopTimer();

		if (m_owner.m_model != psxLib::DeviceType::Srv)
			return;

		// Ask the device for its active edit buffer via a regular Roland RQ1. The
		// V55 device wrapper intercepts this address (kAddrActiveEditBuffer is
		// outside the protocol's documented range) and synthesises a proper DT1
		// stream from the firmware's RAM-resident edit buffer. parseSysexMessage
		// picks the reply up and applies it via applyProgramBlock.
		m_owner.sendSysEx(toSysEx(psxLib::srv330::requestActiveEditBuffer(g_deviceId)));
	}

	void Controller::onStateLoaded()
	{
		requestEditBuffer();
	}

	void Controller::requestEditBuffer()
	{
		if (m_model != psxLib::DeviceType::Srv)
			return;

		// Roland's documented address space exposes user-slot saves but not the
		// firmware's live edit buffer. We use kAddrActiveEditBuffer (outside the
		// documented range) — the V55 device wrapper intercepts the RQ1 and
		// synthesises a regular Roland DT1 stream from the firmware's actual
		// active edit buffer. Same path is used at startup and after front-panel
		// edits via the RefreshTimer.
		sendSysEx(toSysEx(psxLib::srv330::requestActiveEditBuffer(g_deviceId)));
	}

	void Controller::requestEditBufferDelayed(const int _delayMs)
	{
		// startTimer restarts if already running, so a burst of front-panel button
		// presses collapses into a single refresh _delayMs after the last press.
		m_refreshTimer.startTimer(_delayMs);
	}

	void Controller::sendParameterChange(const pluginLib::Parameter& _parameter, pluginLib::ParamValue _value, pluginLib::Parameter::Origin _origin)
	{
		const auto& desc = _parameter.getDescription();

		if (desc.page == g_paramPagePatch)
		{
			if (m_model == psxLib::DeviceType::Srv)
			{
				// Host param ranges in parameterDescriptions_srv330.json already match the
				// SRV-330 native ranges per Table-2.2.3 of the protocol manual, so no scaling
				// is needed here — the int16 cast just packs the value for the DT1 payload.
				sendSysEx(toSysEx(psxLib::srv330::setTemporaryParameter(
					g_deviceId,
					static_cast<psxLib::srv330::ParamNumber>(desc.index),
					static_cast<int16_t>(_value))));
			}
			// SDE / SDX: protocol modules not yet implemented.
			return;
		}

		if (desc.page == g_paramPagePluginOnly)
		{
			// Per the SRV-330 OM, algorithm is bound to the Program Number — the
			// firmware exposes no "set algorithm" command. So the dropdown loads
			// the first factory preset that uses the requested algorithm; the
			// user lands on a neutral patch and can edit from there.
			if (m_model == psxLib::DeviceType::Srv && desc.name == "AlgorithmNumber")
			{
				if (auto* p = dynamic_cast<Processor*>(&getProcessor()))
				{
					const auto idx = p->findFirstProgramByAlgorithm(static_cast<uint8_t>(_value));
					if (idx >= 0)
						p->setCurrentProgram(idx);
				}
				return;
			}

			std::vector<synthLib::SMidiEvent> events;
			psxLib::SysexRemoteControl::sendSysexParameter(events,
				static_cast<uint8_t>(desc.page),
				static_cast<uint8_t>(desc.index),
				static_cast<uint8_t>(_value));
			// sendSysexParameter tags events MidiEventSource::Internal — that source is
			// only routed to the editor in the default MIDI matrix, so events never
			// reach the device. We're on the editor side sending host->device, retag
			// as Editor so the matrix routes correctly.
			for (auto& ev : events)
			{
				ev.source = synthLib::MidiEventSource::Editor;
				sendMidiEvent(ev);
			}
			return;
		}
	}

	void Controller::applyRomPatch(const std::vector<uint8_t>& _rawPatch)
	{
		if (m_model != psxLib::DeviceType::Srv)
			return;	// SDE / SDX decoders not yet implemented

		const auto block = psxLib::srv330::decodeRomPatch(_rawPatch.data(), _rawPatch.size());
		if (!block)
			return;

		// Reset every patch param to its default before applying the new patch — otherwise
		// parameters that aren't present in the new patch's slot list (algorithm-dependent)
		// would keep the previous patch's value.
		for (uint8_t pn = 0; pn < static_cast<uint8_t>(psxLib::srv330::ParamNumber::EndOfParameterList); ++pn)
		{
			const auto& params = findSynthParam(0, g_paramPagePatch, pn);
			for (auto* p : params)
				p->setValueFromSynth(p->getDescription().defaultValue, pluginLib::Parameter::Origin::PresetChange);
		}

		// The firmware already loaded the patch via the Program Change that preceded this
		// call, so the audio side is correct. Only update JUCE parameters here, with origin
		// PresetChange so the framework doesn't forward each value back to the synth (which
		// would flood the firmware's MIDI input — the SRV-330 shows "SysEx overflow" on the
		// LCD).
		for (const auto& slot : block->slots)
		{
			const auto paramIndex = static_cast<uint8_t>(static_cast<uint16_t>(slot.number) & 0xFF);

			const auto& params = findSynthParam(0, g_paramPagePatch, paramIndex);
			for (auto* p : params)
				p->setValueFromSynth(slot.value, pluginLib::Parameter::Origin::PresetChange);
		}

		// Algorithm lives at offset 0x24 in the program block (not in the slot list) and is
		// surfaced as the page-1 plugin-only parameter "AlgorithmNumber". Sync it so editor
		// logic that depends on the loaded algorithm (e.g. Trancy's tab-visibility rules)
		// reflects the new patch. The firmware itself loaded the algorithm via the PC that
		// preceded this call, so we only need to update the JUCE side here.
		const auto algoIdx = getParameterIndexByName("AlgorithmNumber");
		if (algoIdx != InvalidParameterIndex)
		{
			if (auto* p = getParameter(algoIdx, 0))
				p->setValueFromSynth(static_cast<int>(block->algorithm), pluginLib::Parameter::Origin::PresetChange);
		}

		m_lastLoadedBlock = block;

		getProcessor().updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withProgramChanged(true));
	}

	void Controller::applyProgramBlock(const psxLib::srv330::ProgramBlock& _block)
	{
		// Reset every patch param to its JSON default before applying — slots not present
		// in this program's slot list (algorithm-dependent) would otherwise keep stale
		// values from whatever was loaded before.
		for (uint8_t pn = 0; pn < static_cast<uint8_t>(psxLib::srv330::ParamNumber::EndOfParameterList); ++pn)
		{
			const auto& params = findSynthParam(0, g_paramPagePatch, pn);
			for (auto* p : params)
				p->setValueFromSynth(p->getDescription().defaultValue, pluginLib::Parameter::Origin::PresetChange);
		}

		for (const auto& slot : _block.slots)
		{
			const auto paramIndex = static_cast<uint8_t>(static_cast<uint16_t>(slot.number) & 0xFF);
			const auto& params = findSynthParam(0, g_paramPagePatch, paramIndex);
			for (auto* p : params)
				p->setValueFromSynth(slot.value, pluginLib::Parameter::Origin::PresetChange);
		}

		const auto algoIdx = getParameterIndexByName("AlgorithmNumber");
		if (algoIdx != InvalidParameterIndex)
		{
			if (auto* p = getParameter(algoIdx, 0))
				p->setValueFromSynth(static_cast<int>(_block.algorithm), pluginLib::Parameter::Origin::PresetChange);
		}

		m_lastLoadedBlock = _block;

		getProcessor().updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withProgramChanged(true));
	}

	bool Controller::buildCurrentPatchSysex(std::vector<uint8_t>& _out) const
	{
		if (m_model != psxLib::DeviceType::Srv || !m_lastLoadedBlock)
			return false;

		// Start from the last-loaded block so the slot list reflects the active
		// algorithm's parameter set. Override each slot's value from the live JUCE
		// parameter so unsaved knob movements get captured.
		auto block = *m_lastLoadedBlock;

		for (auto& slot : block.slots)
		{
			const auto paramIndex = static_cast<uint8_t>(static_cast<uint16_t>(slot.number) & 0xFF);
			const auto& params = findSynthParam(0, g_paramPagePatch, paramIndex);
			if (!params.empty() && params.front())
				slot.value = static_cast<int16_t>(params.front()->getUnnormalizedValue());
		}

		// Algorithm sits on the plugin-only page (no Roland ParamNumber slot for it),
		// so update it from the AlgorithmNumber JUCE param directly.
		const auto algoIdx = getParameterIndexByName("AlgorithmNumber");
		if (algoIdx != InvalidParameterIndex)
		{
			if (const auto* p = getParameter(algoIdx, 0))
				block.algorithm = static_cast<psxLib::srv330::Algorithm>(p->getUnnormalizedValue());
		}

		_out = psxLib::srv330::encodeRomPatch(block);
		return true;
	}

	void Controller::loadUserPatch(const std::vector<uint8_t>& _romPatch)
	{
		if (m_model != psxLib::DeviceType::Srv)
			return;

		const auto block = psxLib::srv330::decodeRomPatch(_romPatch.data(), _romPatch.size());
		if (!block)
			return;

		// Stage 1: emit the program block as a Roland Individual-Programs DT1 stream
		// targeting User Slot 1 (programIndex 0 → sysex 10 08 00H → V55 RAM 0x5B2).
		// Slot 1 is reserved as the editor's scratch — loading any non-ROM patch
		// overwrites it. The firmware decodes the nibble-encoded payload into the
		// compact 425-byte form on receipt.
		const auto segments = psxLib::srv330::buildProgramWrite(g_deviceId, 0, *block);
		for (const auto& seg : segments)
			sendSysEx(toSysEx(seg));

		// Stage 2: PC to slot 1 (program 0 in 0-indexed terms). The firmware copies
		// User Slot 1 → edit buffer at V55 RAM 0x408. Algorithm + every slot snaps
		// across in one go, which is the only documented way to switch algorithm.
		sendMidiEvent(0xC0, 0, 0);

		// Stage 3: mirror the patch in the JUCE parameters with origin=PresetChange
		// so the framework doesn't re-transmit each value. The firmware audio path
		// is already correct after the PC; this only updates the editor side.
		applyRomPatch(_romPatch);
	}

	bool Controller::parseSysexMessage(const pluginLib::SysEx& _sysex, synthLib::MidiEventSource _source)
	{
		// F0 7D — custom LCD / LED / plugin-only-param transport (shared by all 3 devices).
		// Both parsers see the message: the LCD attaches listeners for LCD/CG/LED events
		// to its own SysexRemoteControl, the controller's m_sysexRemote fires evParamChanged
		// for SetParam events that update the matching JUCE parameter.
		const bool lcdHandled  = m_lcd && m_lcd->parseSysex(_sysex);
		const bool selfHandled = m_sysexRemote.receive(_sysex);
		if (lcdHandled || selfHandled)
			return true;

		if (m_model == psxLib::DeviceType::Srv)
		{
			// F0 41 .. 59 — native Roland RQ1/DT1.
			if (const auto parsed = psxLib::srv330::parse(_sysex.data(), _sysex.size()))
			{
				if (parsed->kind == psxLib::srv330::ParsedMessage::Kind::DataSet1)
				{
					// Temp-buffer broadcast: one parameter (8-bit number + signed 16-bit value).
					if (parsed->address == psxLib::srv330::kAddrTemporaryBuffer &&
						parsed->dataSize >= psxLib::srv330::kTempBufferSize)
					{
						const auto paramNumber = psxLib::srv330::unpackNibble8(parsed->data + psxLib::srv330::kTempBufferParamNumber);
						const auto paramValue  = psxLib::srv330::unpackNibble16(parsed->data + psxLib::srv330::kTempBufferParamValue);

						const auto& params = findSynthParam(0, g_paramPagePatch, paramNumber);
						for (auto* param : params)
							param->setValueFromSynth(paramValue, pluginLib::Parameter::Origin::PresetChange);
						return true;
					}

					// Active-edit-buffer reply synthesised by the device wrapper at
					// kAddrActiveEditBuffer (an address outside the protocol's
					// documented space, so the real firmware never targets it).
					// Standard program-block sysex format — accumulate segments and
					// decode with decodeProgramBlock.
					if (parsed->address >= psxLib::srv330::kAddrActiveEditBuffer &&
						parsed->address <  psxLib::srv330::kAddrActiveEditBuffer +
						                   psxLib::srv330::kProgramBlockStride)
					{
						const uint32_t programBase = psxLib::srv330::kAddrActiveEditBuffer;
						const auto offset = parsed->address - programBase;

						if (!m_pendingProgramActive || m_pendingProgramBaseAddress != programBase)
						{
							m_pendingProgram.fill(0xFF);
							m_pendingProgramBaseAddress = programBase;
							m_pendingProgramActive = true;
						}

						const auto copyMax  = m_pendingProgram.size() - offset;
						const auto copySize = std::min(parsed->dataSize, copyMax);
						std::memcpy(m_pendingProgram.data() + offset, parsed->data, copySize);

						if (auto block = psxLib::srv330::decodeProgramBlock(m_pendingProgram.data(), m_pendingProgram.size()))
							applyProgramBlock(*block);

						return true;
					}
				}
			}
		}

		return false;
	}
}
