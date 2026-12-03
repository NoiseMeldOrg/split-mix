#pragma once

#include "Widgets.h"

// The sheets that open over the main screen: one layer, one tile, the cabinets,
// choose a sound, and the settings. They all have one size (600 by 520) and one top edge,
// and stay open until Done (design/README.md).

namespace splitmix::ui
{
class SheetPage;

class SheetLayer final : public juce::Component
{
public:
    explicit SheetLayer (Ui&);
    ~SheetLayer() override;

    // `what`: a layer number for Sheet::layer, a parameter id for Sheet::tile.
    void open (Sheet, const juce::String& what);
    void close();
    bool isOpen() const noexcept { return kind != Sheet::none; }
    Sheet getKind() const noexcept { return kind; }

    void refresh();   // called by the screen's timer: the sheet follows the parameters

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    // Moves keyboard focus onto the open sheet's first control (Done).
    void focusFirstControl();

    // Finds a button of the open sheet by its text. For the tests.
    Button* findButton (const juce::String& text) const;
    SearchBox* findSearch() const;
    Segmented* findSegmented (int index) const;

    static juce::Rectangle<float> sheetBox() { return { 180.0f, 62.0f, 600.0f, 520.0f }; }

private:
    Ui& ui;
    Sheet kind = Sheet::none;
    juce::String what;
    std::unique_ptr<SheetPage> page;
    Button done;
};
} // namespace splitmix::ui
