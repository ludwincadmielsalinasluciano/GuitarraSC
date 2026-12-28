#pragma once
#include "ChainView.h"

namespace gsc
{
// Cajón de la biblioteca: presets, capturas NAM, respuestas de cabina y catálogo de bloques.
class Browser final : public juce::Component, private juce::ListBoxModel
{
public:
    explicit Browser (Rig&);
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void (FileKind, const juce::File&)> onFile;
    std::function<void (const juce::String& type)> onType;
    std::function<void()> onClose;
    void mouseMove (const juce::MouseEvent& e) override { const auto p = e.getEventRelativeTo (&list).getPosition(); hover (list.contains (p) ? list.getRowContainingPosition (p.x, p.y) : -1); }
    void mouseExit (const juce::MouseEvent&) override { hover (-1); }
    void openTab (int t) { setTab (t); }                // 0 presets, 1 NAM, 2 IR, 3 bloques
private:
    enum Tab { tabPresets, tabNam, tabIr, tabBlocks };
    struct Row { juce::String text, detail, drag; int index = -1; bool header = false; const BlockType* type = nullptr; int model = 0; juce::File file; std::vector<std::pair<juce::Colour, bool>> blocks; };
    void setTab (int);
    void hover (int row) { if (row == hovered) return; const int old = std::exchange (hovered, row); list.repaintRow (old); list.repaintRow (row); }
    void import();
    int getNumRows() override { return (int) rows.size(); }
    void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
    void listBoxItemClicked (int, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override { activate (row); }
    juce::var getDragSourceDescription (const juce::SparseSet<int>&) override;
    juce::String getTooltipForRow (int) override;
    juce::String getNameForRow (int r) override { return juce::isPositiveAndBelow (r, (int) rows.size()) ? rows[(size_t) r].text : juce::String(); }
    void activate (int);
    const juce::Image& picture (const BlockType&, int model);
    void setFilter (int);
    Rig& rig; int tab = tabPresets; std::vector<Row> rows;
    juce::OwnedArray<BarButton> tabs; juce::TextEditor search; juce::ListBox list; BarButton first { "" }, second { "" }, close { {}, "Cerrar la biblioteca", Icon::close };
    juce::OwnedArray<BarButton> filters; int filter = 0;                                       // en Bloques: todos o una familia
    std::map<std::pair<const BlockType*, int>, juce::Image> pictures; int hovered = -1;
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace gsc
