#pragma once
#include "ChainView.h"

namespace gsc
{
// Columna izquierda: presets, capturas NAM, respuestas de cabina y catálogo de bloques.
class Browser final : public juce::Component, private juce::ListBoxModel
{
public:
    explicit Browser (Rig&);
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void (FileKind, const juce::File&)> onFile;
    std::function<void (const juce::String& type)> onType;
private:
    enum Tab { tabPresets, tabNam, tabIr, tabBlocks };
    struct Row { juce::String text, detail, drag; int index = -1; bool header = false; juce::Colour dot; juce::File file; };
    void setTab (int);
    void import();
    int getNumRows() override { return (int) rows.size(); }
    void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
    void listBoxItemClicked (int, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override { activate (row); }
    juce::var getDragSourceDescription (const juce::SparseSet<int>&) override;
    juce::String getTooltipForRow (int) override;
    juce::String getNameForRow (int r) override { return juce::isPositiveAndBelow (r, (int) rows.size()) ? rows[(size_t) r].text : juce::String(); }
    void activate (int);
    Rig& rig; int tab = tabPresets; std::vector<Row> rows;
    juce::OwnedArray<BarButton> tabs; juce::TextEditor search; juce::ListBox list; BarButton first { "" }, second { "" };
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace gsc
