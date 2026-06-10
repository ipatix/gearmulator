#include "psxEditor.h"

#include <juceRmlPlugin/skinConverter/skinConverterOptions.h>

#include "psxController.h"
#include "psxPatchManager.h"

#include "baseLib/filesystem.h"

#include "jucePluginEditorLib/midiPorts.h"
#include "jucePluginEditorLib/pluginProcessor.h"
#include "juceRmlUi/rmlElemButton.h"

#include "juceRmlUi/rmlElemComboBox.h"

#include "RmlUi/Core/ElementDocument.h"

namespace juceRmlUi
{
	class ElemButton;
}

namespace psxJucePlugin
{
	Editor::Editor(jucePluginEditorLib::Processor& _processor, const jucePluginEditorLib::Skin& _skin)
		: jucePluginEditorLib::Editor(_processor, _skin)
		, m_controller(dynamic_cast<Controller&>(_processor.getController()))
	{
	}
	void Editor::create()
	{
		jucePluginEditorLib::Editor::create();

		if(auto* romSelector = findChild<juceRmlUi::ElemComboBox>("romselector", false))
		{
			const auto roms = psxLib::RomLoader::findROMs();

			if (roms.size() == 0)
				romSelector->addOption("<No ROM found>");
			else
			{
				for (const auto& rom : roms)
				{
					if (rom.isValid())
					{
						const auto& name = rom.getName();
						romSelector->addOption(name);
					}
				}
			}

			romSelector->setValue(0);
			romSelector->SetProperty(Rml::PropertyId::PointerEvents, Rml::Style::PointerEvents::None);
		}

		if (auto* lcd = findChild("lcdSmall"))
		{
			m_lcdSmall.reset(new psxLcdSmall(lcd));
		}

		if (auto* lcd = findChild("lcd"))
		{
			m_lcd.reset(new psxLcd(lcd, m_lcdSmall.get()));
			m_controller.setLCD(m_lcd.get());
		}

		m_midiPorts.reset(new jucePluginEditorLib::MidiPorts(*this, getProcessor()));

		onPartChanged.set(m_controller.onCurrentPartChanged, [this](const uint8_t& _part)
		{
			setCurrentPart(_part);
		});

		addButton("btProgram", psxLib::ButtonType::SwitchTypeProgramN);
		addButton("btFunc1", psxLib::ButtonType::SwitchTypeFunc1);
		addButton("btUp", psxLib::ButtonType::SwitchTypeUp);
		addButton("btEdit", psxLib::ButtonType::SwitchTypeEdit);
		addButton("btSystem", psxLib::ButtonType::SwitchTypeSystem);
		addButton("btExit", psxLib::ButtonType::SwitchTypeExit);
		addButton("btFunc2", psxLib::ButtonType::SwitchTypeFunc2);
		addButton("btFunc3", psxLib::ButtonType::SwitchTypeFunc3);
		addButton("btDown", psxLib::ButtonType::SwitchTypeDown);
		addButton("btPage", psxLib::ButtonType::SwitchTypePage);
		addButton("btMemory", psxLib::ButtonType::SwitchTypeMemory);
		addButton("btBypass", psxLib::ButtonType::SwitchTypeBypass);

		if (m_lcd.get() != nullptr)
		{
			m_lcd->m_sysexRemote.evLedsChanged.addListener([&](const std::array<bool, 24>& _ledStates)
			{
				const auto btSystem = findChild<juceRmlUi::ElemButton>("btSystem");
				const auto btPage = findChild<juceRmlUi::ElemButton>("btPage");
				const auto btMemory = findChild<juceRmlUi::ElemButton>("btMemory");
				const auto btBypass = findChild<juceRmlUi::ElemButton>("btBypass");
				const auto btEdit = findChild<juceRmlUi::ElemButton>("btEdit");

				if (btPage != nullptr) btPage->SetPseudoClass("ledOn", _ledStates[0]);
				if (btMemory != nullptr) btMemory->SetPseudoClass("ledOn", _ledStates[1]);
				if (btBypass != nullptr) btBypass->SetPseudoClass("ledOn", _ledStates[2]);
				if (btEdit != nullptr) btEdit->SetPseudoClass("ledOn", _ledStates[3]);
				if (btSystem != nullptr) btSystem->SetPseudoClass("ledOn", _ledStates[4]);
			});
		}
	}

	jucePluginEditorLib::patchManager::PatchManager* Editor::createPatchManager(Rml::Element* _parent)
	{
		return new PatchManager(*this, _parent);
	}

	void Editor::initSkinConverterOptions(rmlPlugin::skinConverter::SkinConverterOptions& _skinConverterOptions)
	{
		jucePluginEditorLib::Editor::initSkinConverterOptions(_skinConverterOptions);

		_skinConverterOptions.idReplacements.insert({"ContainerPatchManager", "container-patchmanager"});
	}

	Editor::~Editor()
	{
		m_controller.setLCD({});
		m_midiPorts.reset();
	}

	std::pair<std::string, std::string> Editor::getDemoRestrictionText() const
	{
		return {};
	}

	void Editor::addButton(const std::string& _name, psxLib::ButtonType _type)
	{
		const auto bt = findChild<juceRmlUi::ElemButton>(_name);

		juceRmlUi::EventListener::Add(bt, Rml::EventId::Mousedown, [this, _type](Rml::Event& _event)
		{
			toggleButton(_type, true);
		});

		juceRmlUi::EventListener::Add(bt, Rml::EventId::Mouseup, [this, _type](Rml::Event& _event)
		{
			toggleButton(_type, false);
		});
	}

	void Editor::toggleButton(psxLib::ButtonType _type, bool _pressed)
	{
		if (_pressed)
			m_downButtons |= static_cast<uint16_t>(_type);
		else
			m_downButtons &= ~static_cast<uint16_t>(_type);

		std::vector<synthLib::SMidiEvent> midiData;

		psxLib::SysexRemoteControl::sendSysexButtons(midiData, m_downButtons);

		for (const auto& data : midiData)
			m_controller.sendSysEx(data.sysex);

		// Front-panel edits don't trigger any MIDI from the SRV-330 firmware (manual
		// §2 — only EXP-pedal CC and MIDI-THRU bypass are transmitted). Schedule a
		// delayed pull of the edit buffer so any parameter changes the user makes via
		// UP/DOWN/EDIT/etc. eventually show up in the JUCE editor. Repeated button
		// presses within the delay window coalesce to a single refresh.
		m_controller.requestEditBufferDelayed();
	}
}
