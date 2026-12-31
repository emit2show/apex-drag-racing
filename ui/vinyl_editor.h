#pragma once

#include "../render/car_renderer.h"
#include "color_picker.h"

#include <set>
#include <string>
#include <vector>

namespace drag {

// Vinyls the way big racing games do them: pick a shape from a catalogue with pictures, then move, turn and stretch it
// directly on the car. Layers can be reordered, copied and removed.
class VinylEditor {
public:
    static constexpr int kMaxLayers = 100;
    static constexpr size_t kMaxOwn = 20;  // paint jobs the player can keep

    void Reset();
    bool Placing() const { return mode_ == Mode::PLACE; }
    bool HandlesBack() const { return mode_ != Mode::LAYERS; }

    // Side panel: the list of layers or the catalogue
    void DrawPanel(const GameDatabase& db, OwnedCar& car, const std::set<std::string>& won, std::vector<LiveryDef>& own, const InputState& in, EngineAudioSynth& audio, CarRenderer& renderer, Rectangle panel);
    // Leaving the page with a livery on trial: the car gets back what it had
    void DropTrial(OwnedCar& car);
    // Once after the paint jobs of the player changed: time to save the game
    bool TakeChanged() { const bool was = changed_; changed_ = false; return was; }
    // Outline of the chosen layer over the preview of the car
    void DrawSelection(const OwnedCar& car, const CarRenderAnchors& at) const;
    // Full screen view where the layer is placed by hand
    void DrawPlacement(const GameDatabase& db, OwnedCar& car, const InputState& in, EngineAudioSynth& audio, CarRenderer& renderer, float dt, int sw, int sh);

private:
    enum class Mode { LAYERS, CATALOG, PLACE, LIVERIES, GROUP, PICK };

    void DrawLayers(const GameDatabase& db, OwnedCar& car, const InputState& in, EngineAudioSynth& audio, Rectangle panel);
    void DrawCatalog(const GameDatabase& db, OwnedCar& car, const InputState& in, EngineAudioSynth& audio, Rectangle panel);
    void DrawLiveries(const GameDatabase& db, OwnedCar& car, const std::set<std::string>& won, std::vector<LiveryDef>& own, const InputState& in, EngineAudioSynth& audio, CarRenderer& renderer, Rectangle panel);
    void DrawLayerStrip(const GameDatabase& db, const OwnedCar& car, Rectangle area) const;
    void DrawGroup(OwnedCar& car, const InputState& in, EngineAudioSynth& audio, Rectangle panel);
    void DrawPick(const GameDatabase& db, OwnedCar& car, const InputState& in, EngineAudioSynth& audio, Rectangle panel);
    void StartPlacing(const OwnedCar& car, bool is_new, int group = 0);
    bool StartPicking(const OwnedCar& car, int group);
    void GatherGroups(OwnedCar& car);
    bool MoveBlock(OwnedCar& car, int step);
    void ShapeCorners(VinylLayer& vl, const CarRenderAnchors& at, const InputState& in, EngineAudioSynth& audio, float dt, int sw, int sh);
    // A layer painted by hand: opens an empty one, or one that exists to go on with it
    void StartPainting(OwnedCar& car, const CarDef& def, bool is_new);
    void PaintLayer(const GameDatabase& db, OwnedCar& car, VinylLayer& vl, const CarRenderAnchors& at, const InputState& in, EngineAudioSynth& audio, float dt, int sw, int sh);
    void EndStroke();
    void FrameGroup(const OwnedCar& car, float length, float height);
    void ApplyFrame(OwnedCar& car, float length, float height) const;

    Mode mode_ = Mode::LAYERS;
    bool fresh_ = false;     // the button that opened a view must not also act in it
    int selected_ = -1;      // layer index; -1 = the "new vinyl" row
    int category_ = 0;
    int cursor_ = 0;
    bool placing_new_ = false;
    std::vector<VinylLayer> before_;
    int choice_ = 0;         // line of the menu of a group
    int group_ = 0;          // the group whose layers are being ticked
    std::vector<bool> picked_;
    int moving_ = 0;         // the group being placed by hand, 0 = only the chosen layer
    bool frame_ready_ = false;
    VinylLayer frame_;       // box around that group, and how it was at the start
    VinylLayer frame_was_;
    bool shaping_ = false;   // the corners of the layer are being moved, instead of the layer
    int corner_ = VinylCorners::TOP_RIGHT;
    VinylCorners shape_was_;
    bool pulling_ = false;
    bool new_by_hand_ = false;                  // which of the two buttons for a new layer has the focus
    bool painting_ = false;                     // the chosen layer is under the brush
    std::shared_ptr<HandPainting> hand_;        // what it is painted on, shared with the layer
    int brush_ = 0;
    float brush_size_ = 90.0f;                  // on the canvas
    bool rubbing_ = false;
    bool stroking_ = false;
    Vector2 brush_at_{552.0f, 330.0f};          // on the screen, moved by the stick
    float full_since_ = -10.0f;
    LiveryDef was_;          // the paint before trying liveries on
    int livery_class_ = 1;
    bool changed_ = false;
    int livery_ = 0;
    ColorPicker color_;
    Vector2 drag_{0.0f, 0.0f};
    bool dragging_ = false;
    // The press that opened a page does not count for what is held down on it, until it is let go
    bool old_press_ = false;
    bool Held(Rectangle r) const;
    float place_zoom_ = 1.0f;
    Vector2 place_pan_{0.0f, 0.0f};
    bool place_panning_ = false;
    Vector2 place_pan_last_{0.0f, 0.0f};
};

}  // namespace drag
