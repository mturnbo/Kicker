# Project Overview & Stack
- **Framework:** JUCE (C++20)
- **Build System:** CMake (use CMake presets or `cmake -B build` — do not edit `.jucer` files manually unless explicitly instructed).
- **Targets:** VST3, AU, Standalone

# Build & Verification Commands
- **Configure:** `cmake -B build -DCMAKE_BUILD_TYPE=Debug`
- **Build:** `cmake --build build --config Debug -j`
- **Run Tests:** `ctest --test-dir build --output-on-failure`
- **Plugin Validation:** Run `pluginval` (if installed) against the built `.vst3` or `.component` binary after major parameter or state changes.

# Critical Real-Time Audio Thread Rules (`processBlock`)
NEVER violate real-time safety inside `processBlock()`, `prepareToPlay()` (during active audio), or any DSP method called on the audio thread:
1. **No Memory Allocation:** Never use `new`, `delete`, `malloc`, `std::vector::push_back`, `std::string` concatenation, or resizing containers on the audio thread. Pre-allocate all buffers in `prepareToPlay()`.
2. **No Locks or Blocking:** Never use `std::mutex`, `juce::CriticalSection`, file I/O, or network calls on the audio thread. Use `std::atomic` (with `memory_order_relaxed` where appropriate) or lock-free FIFOs (`juce::AbstractFifo`) for thread communication.
3. **No UI Calls:** Never touch `juce::Component` or `juce::MessageManager` from the audio thread.
4. **Denormal Protection:** Always include `juce::ScopedNoDenormals noDenormals;` at the top of `processBlock()`.

# JUCE Architecture & State Management
- **Parameters:** Manage all user-facing parameters via `juce::AudioProcessorValueTreeState` (APVTS). Use `AudioProcessorValueTreeState::SliderAttachment` / `ButtonAttachment` / `ComboBoxAttachment` in the editor rather than manual listener callbacks.
- **Parameter Smoothing:** Always smooth gain, frequency, and filter parameters using `juce::SmoothedValue` to prevent zipper noise.
- **State Serialization:** Ensure `getStateInformation` and `setStateInformation` cleanly serialize and restore the APVTS `ValueTree`.
- **UI & Graphics:** 
  - Keep `paint()` lightweight; cache complex static backgrounds into a `juce::Image` or enable `setBufferedToImage(true)`.
  - Avoid allocating `juce::Font`, `juce::Path`, or `juce::ColourGradient` inside tight paint loops if they can be cached.
  - Use `juce::Timer` or `juce::VBlankAttachment` for meter/visualizer updates—never drive repaints directly from `processBlock()`.

# Coding Style & Conventions
- Prefer `juce::dsp` modules (`juce::dsp::ProcessSpec`, `juce::dsp::AudioBlock`, `juce::dsp::Gain`, etc.) for standard building blocks.
- Use `JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClassName)` on all `Component` and processor classes.
- Keep DSP logic decoupled from `AudioProcessor` in standalone C++ classes so it can be unit-tested independently without instantiating a full plugin wrapper.

# Workflow Instructions
1. Before writing code for a new DSP feature or UI refactor, outline a brief implementation plan.
2. After modifying C++ source or `CMakeLists.txt`, run the CMake build command to verify zero compiler warnings or errors before finishing.

