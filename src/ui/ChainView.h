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
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hoverGap = hoverSpare = hoverTile = -1; repaint(); }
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
    // Un tramo de cable. `from` es el bloque que lo alimenta (0 = la entrada) y `before`, el tramo que alimenta a ese bloque.
    struct Wire { juce::Path path; float start, length; std::uint32_t from; int before; juce::Colour colour; float level = 0; };
    struct Picture { juce::Image image; std::vector<float> state; juce::String words; };
    void connect();
    bool energise();                                    // pone color y nivel a cada tramo; verdadero si algo cambió
    void paintLight (juce::Graphics&);
    void paintWires (juce::Graphics&);
    void paintDevice (juce::Graphics&, const Tile&, const Slot&, juce::Point<float> offset, int caption);       // rótulo: 1 debajo, −1 encima, 0 sin él
    void paintCaption (juce::Graphics&, juce::Rectangle<float>, const Slot&, bool above) const;
    bool captions = true; float spacing = 36;
    float levelOf (std::uint32_t uid) const { const auto it = sounding.find (uid); return it != sounding.end() ? it->second : 0.0f; }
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
    int hoverGap = -1, hoverSpare = -1, hoverTile = -1, dropAt = -1, dragging = -1;
    juce::Point<float> grab, dragPos;
    std::vector<float> seen;
    std::vector<Wire> wires; std::map<std::uint32_t, float> sounding; std::map<std::uint32_t, Picture> pictures; float travel = 0, inLevel = 0, outLevel = 0, drawnIn = 0, drawnOut = 0;
    juce::String tip;
};
} // namespace gsc
