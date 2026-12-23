#pragma once
#include "Controls.h"
#include "Device.h"

namespace gsc
{
// Lo que se está editando abajo: un bloque, la entrada, la salida o nada.
struct Selection { enum class Kind { none, input, block, output } kind = Kind::none; std::uint32_t uid = 0; bool operator== (const Selection&) const = default; };

void showAddMenu (juce::Component& near, Rig&, int position, bool lower, std::function<void (std::uint32_t)> added);
juce::PopupMenu blockMenu (Rig&, std::uint32_t uid, std::function<void (std::uint32_t)> select);
void addMidiItems (juce::PopupMenu&, Rig&, std::uint32_t uid, int param);

// La cadena: entrada, bloques en orden y salida. Entre separar y unir hay dos filas, A y B. Lo que sobra a la derecha son huecos para agregar.
class ChainView final : public juce::Component, public juce::SettableTooltipClient, public juce::DragAndDropTarget
{
public:
    explicit ChainView (Rig&);
    std::function<void (Selection)> onSelect;
    void select (Selection);
    void step (int direction);                          // elige el vecino, de la entrada a la salida
    void rebuild();
    void poll();
    void showMeters (bool);                             // cuando no caben las tarjetas de nivel
    juce::Rectangle<float> boxOf (std::uint32_t uid) const { for (auto& t : tiles) if (t.uid == uid) return t.box; return {}; }

    void paint (juce::Graphics&) override;
    void resized() override { layout(); }
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hoverGap = hoverSpare = -1; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    juce::String getTooltip() override { return tip; }

    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.isString(); }
    void itemDragMove (const SourceDetails& d) override { dropAt = gapNear (d.localPosition.toFloat()); repaint(); }
    void itemDragExit (const SourceDetails&) override { dropAt = -1; repaint(); }
    void itemDropped (const SourceDetails&) override;
    void dropFiles (const juce::Array<juce::File>&, juce::Point<int>);
    FileKind kindAt (juce::Point<int>) const;           // qué archivos usa el bloque que hay ahí

private:
    struct Tile { std::uint32_t uid; juce::Rectangle<float> box; };
    struct Gap { juce::Point<float> at; int index; bool lower, lane; };         // hueco donde se puede soltar: posición en la cadena y camino
    struct Fork { juce::Rectangle<float> split, join; float top, bottom; std::vector<juce::Rectangle<float>> a, b; };
    void layout();
    float place (float scale, float x);
    int gapNear (juce::Point<float>) const;
    int tileAt (juce::Point<float>) const;
    void change (Selection);
    void setScroll (float);

    Rig& rig;
    std::vector<Tile> tiles; std::vector<Gap> gaps; std::vector<Fork> forks; std::vector<juce::Rectangle<float>> spare;
    juce::Rectangle<float> inBox, outBox, viewport;
    Selection selection;
    Meter inMeter, outL, outR;
    float scroll = 0, content = 0;
    int hoverGap = -1, hoverSpare = -1, dropAt = -1, dragging = -1;
    juce::Point<float> grab, dragPos;
    std::vector<float> seen;
    juce::String tip;
};
} // namespace gsc
