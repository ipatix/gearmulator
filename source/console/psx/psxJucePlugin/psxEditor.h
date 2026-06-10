#pragma once

#include "jucePluginEditorLib/pluginEditor.h"

#include "jucePluginLib/patchdb/patch.h"
#include "psxLib/types.h"

namespace jucePluginEditorLib
{
	class MidiPorts;
	class Processor;
}

namespace psxJucePlugin
{
	class Controller;

	class Editor final : public jucePluginEditorLib::Editor
	{
	public:
		Editor(jucePluginEditorLib::Processor& _processor, const jucePluginEditorLib::Skin& _skin);
		~Editor() override;

		Editor(Editor&&) = delete;
		Editor(const Editor&) = delete;
		Editor& operator = (Editor&&) = delete;
		Editor& operator = (const Editor&) = delete;

		void create() override;

		jucePluginEditorLib::patchManager::PatchManager* createPatchManager(Rml::Element* _parent) override;

		void initSkinConverterOptions(rmlPlugin::skinConverter::SkinConverterOptions&) override;
		
		std::pair<std::string, std::string> getDemoRestrictionText() const override;

		Controller& getpsxController() const { return m_controller; }

	private:
		void addButton(const std::string& _name, psxLib::ButtonType _type);
		void toggleButton(psxLib::ButtonType _type, bool _pressed);

		Controller& m_controller;

		std::unique_ptr<jucePluginEditorLib::MidiPorts> m_midiPorts;

		baseLib::EventListener<uint8_t> onPartChanged;

		std::array<std::string, 4> m_activePatchNames;

		uint16_t m_downButtons = 0;
	};
}
