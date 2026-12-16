/*******************************************************************************
 The block below describes the properties of this module, and is read by
 the Projucer to automatically generate project code that uses it.

 BEGIN_JUCE_MODULE_DECLARATION

  ID:                 suite_ui
  vendor:             mturnbo
  version:            1.0.0
  name:               Suite UI
  description:        Shared look and feel, fonts and components for the plug-in suite.
  license:            MIT
  minimumCppStandard: 20

  dependencies:       juce_gui_basics, juce_audio_processors

 END_JUCE_MODULE_DECLARATION

*******************************************************************************/

#pragma once
#define SUITE_UI_H_INCLUDED

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

#include "theme/suite_Theme.h"
#include "theme/suite_LookAndFeel.h"
#include "components/suite_KnobRow.h"
#include "components/suite_SegmentedControl.h"
#include "components/suite_ModuleCard.h"
#include "components/suite_FlowGlyph.h"
#include "components/suite_PresetPill.h"
#include "components/suite_PlayBar.h"
#include "components/suite_Header.h"
