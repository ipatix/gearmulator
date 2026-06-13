#include "psxPatchManager.h"

#include <juce_cryptography/juce_cryptography.h>

#include "psxEditor.h"

#include "psxController.h"
#include "psxPluginProcessor.h"

namespace psxJucePlugin
{
	namespace
	{
		pluginLib::patchDB::Data toData(const std::vector<uint8_t>& _src)
		{
			pluginLib::patchDB::Data out;
			out.assign(_src.begin(), _src.end());
			return out;
		}
	}

	PatchManager::PatchManager(Editor& _editor, Rml::Element* _rootElement)
	: jucePluginEditorLib::patchManager::PatchManager(_editor, _rootElement, DefaultGroupTypes)
	, m_editor(_editor)
	, m_processor(_editor.getProcessor())
	, m_controller(_editor.getpsxController())
	{
		// Group ROM presets by their algorithm so the user can drill down
		// "Reverb 1 (Type A)" → all the Reverb-1A factory patches.
		setTagTypeName(pluginLib::patchDB::TagType::CustomA, "Algorithm");
		addGroupTreeItemForTag(pluginLib::patchDB::TagType::CustomA);

		startLoaderThread();

		// One ROM bank for the device's 300 factory presets (PC 100..399 per the OM).
		// We mirror the flat layout of Processor::m_patches so loadRomData can return
		// patches in the same order — patch->program then matches m_patches[program].
		pluginLib::patchDB::DataSource ds;
		ds.type = pluginLib::patchDB::SourceType::Rom;
		ds.bank = 0;
		ds.name = "Factory Presets";
		ds.midiBankNumber = 0;
		addDataSource(ds);
	}

	PatchManager::~PatchManager()
	{
		stopLoaderThread();
	}

	bool PatchManager::requestPatchForPart(pluginLib::patchDB::Data& _data, uint32_t /*_part*/, uint64_t /*_userData*/)
	{
		std::vector<uint8_t> bytes;
		if (!m_controller.buildCurrentPatchSysex(bytes))
			return false;
		_data.assign(bytes.begin(), bytes.end());
		return true;
	}

	bool PatchManager::loadRomData(pluginLib::patchDB::DataList& _results, const uint32_t _bank, uint32_t /*_program*/)
	{
		if (_bank != 0)
			return false;

		auto* psxProc = dynamic_cast<psxJucePlugin::Processor*>(&m_processor);
		if (!psxProc)
			return false;

		const auto& patches = psxProc->getPatches();
		if (patches.empty())
			return false;

		_results.reserve(patches.size());
		for (const auto& p : patches)
			_results.push_back(toData(p.m_rawData));

		return true;
	}

	pluginLib::patchDB::PatchPtr PatchManager::initializePatch(pluginLib::patchDB::Data&& _sysex, const std::string& _defaultPatchName)
	{
		auto p = std::make_shared<pluginLib::patchDB::Patch>();
		p->name = std::string{"Untitled"};

		const auto algoName = "TEST ALGO";
		p->tags.add(pluginLib::patchDB::TagType::CustomA, std::string{algoName});

		// Hash the bytes for duplicate detection. ROM patches have no sysex framing
		// to strip, so we hash the whole payload.
		memcpy(p->hash.data(),
			juce::MD5(_sysex.data(), static_cast<int>(_sysex.size())).getChecksumDataArray(),
			sizeof(p->hash));

		p->sysex = std::move(_sysex);
		return p;
	}

	pluginLib::patchDB::Data PatchManager::applyModifications(const pluginLib::patchDB::PatchPtr& _patch, const pluginLib::FileType& /*_fileType*/, pluginLib::ExportType /*_exportType*/) const
	{
		// Only the name is editable in the patch DB UI right now; rewrite it into
		// the leading 17 bytes. The ROM format has no checksum, so we're done.
		auto data = _patch->sysex;
		return data;
	}

	uint32_t PatchManager::getCurrentPart() const
	{
		return m_controller.getCurrentPart();
	}

	bool PatchManager::activatePatch(const pluginLib::patchDB::PatchPtr& _patch, uint32_t /*_part*/)
	{
		auto* psxProc = dynamic_cast<psxJucePlugin::Processor*>(&m_processor);
		if (!psxProc)
			return false;

		// For ROM presets, route through Processor::setCurrentProgram so the
		// firmware also receives the matching Program Change (algorithm only
		// changes via PC per the OM). _patch->program is the index assigned by
		// the framework at load time, which matches m_patches order.
		const auto src = _patch->source.lock();
		if (src && src->type == pluginLib::patchDB::SourceType::Rom &&
		    _patch->program != pluginLib::patchDB::g_invalidProgram &&
		    _patch->program < static_cast<uint32_t>(psxProc->getPatches().size()))
		{
			psxProc->setCurrentProgram(static_cast<int>(_patch->program));
			return true;
		}

		// Non-ROM patch (file import, captured edit buffer, etc.). Route through
		// the documented two-step path: write the program block to User Slot 1
		// (the editor's scratch slot) via Roland Individual-Programs DT1, then
		// PC to load it into the firmware's edit buffer. Algorithm switches as
		// part of the PC, which is the only way per the OM.
		m_controller.loadUserPatch(std::vector<uint8_t>(_patch->sysex.begin(), _patch->sysex.end()));
		return true;
	}
}
