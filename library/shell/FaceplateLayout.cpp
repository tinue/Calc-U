#include "shell/FaceplateLayout.hpp"

#include "shell/ValueForms.hpp"

namespace calcu::shell {

FittedLayout fitLayout(const FaceplateLayout& layout, int paneWidth, int paneHeight) {
    FittedLayout out;
    if (paneWidth <= 0 || paneHeight <= 0) return out;

    // The largest centred rectangle of the art's aspect ratio in the pane.
    const double imageAspect = layout.imageWidth / layout.imageHeight;
    const double paneAspect = static_cast<double>(paneWidth) / paneHeight;
    int fitW, fitH;
    if (paneAspect > imageAspect) {
        fitH = paneHeight;
        fitW = static_cast<int>(fitH * imageAspect);
    } else {
        fitW = paneWidth;
        fitH = static_cast<int>(fitW / imageAspect);
    }
    out.art = PaneRect{(paneWidth - fitW) / 2, (paneHeight - fitH) / 2, fitW, fitH};

    const PaneRect& art = out.art;
    const auto toPane = [&](const KeyRect& r) {
        const double fx = r.x / layout.imageWidth;
        const double fy = r.y / layout.imageHeight;
        const double fw = r.w / layout.imageWidth;
        const double fh = r.h / layout.imageHeight;
        return PaneRect{art.x + static_cast<int>(fx * art.w), art.y + static_cast<int>(fy * art.h),
                        static_cast<int>(fw * art.w), static_cast<int>(fh * art.h)};
    };
    out.keys.reserve(layout.keyCount);
    for (std::size_t i = 0; i < layout.keyCount; ++i) out.keys.push_back(toPane(layout.keys[i]));
    out.lcd = toPane(layout.lcdRect);
    out.switches.reserve(layout.switchCount);
    for (std::size_t i = 0; i < layout.switchCount; ++i) {
        const FaceplateSwitch& s = layout.switches[i];
        out.switches.push_back(toPane(KeyRect{s.name, s.x, s.y, s.w, s.h}));
    }
    return out;
}

int keyIndex(const FaceplateLayout& layout, std::string_view name) {
    for (std::size_t i = 0; i < layout.keyCount; ++i) {
        if (layout.keys[i].name && name == layout.keys[i].name) return static_cast<int>(i);
    }
    return -1;
}

int heldKeyIndex(const FaceplateLayout& layout, std::string_view name, double artX, double artY) {
    for (std::size_t i = 0; i < layout.keyCount; ++i) {
        const KeyRect& r = layout.keys[i];
        if (r.name && name == r.name && artX >= r.x && artX < r.x + r.w && artY >= r.y && artY < r.y + r.h)
            return static_cast<int>(i);
    }
    return keyIndex(layout, name);
}

const char* overlayAt(const FaceplateSwitch& s, std::string_view position) {
    for (std::size_t i = 0; i < s.positionCount; ++i)
        if (position == s.positions[i].position) return s.positions[i].overlay;
    return nullptr;
}

int switchAt(const FaceplateLayout& layout, double artX, double artY) {
    for (std::size_t i = 0; i < layout.switchCount; ++i) {
        const FaceplateSwitch& s = layout.switches[i];
        if (artX >= s.x && artX < s.x + s.w && artY >= s.y && artY < s.y + s.h) return static_cast<int>(i);
    }
    return -1;
}

int heightForWidth(const FaceplateLayout& layout, int width) {
    if (layout.imageWidth <= 0) return width;
    return static_cast<int>(width * (layout.imageHeight / layout.imageWidth));
}

HitMap hitMap(const FaceplateLayout& layout, double distance) {
    HitMap m;
    for (std::size_t i = 0; i < layout.keyCount; ++i) {
        const KeyRect& k = layout.keys[i];
        m.keys.push_back({machine::KeyId{k.name ? k.name : ""}, Rect{k.x, k.y, k.w, k.h}});
    }
    m.display = Rect{layout.lcdRect.x, layout.lcdRect.y, layout.lcdRect.w, layout.lcdRect.h};
    m.distance = distance;
    return m;
}

sessions::Value faceplateValue(std::string_view model, const FaceplateLayout& layout, double distance,
                               const DotMatrixLayout& lcd) {
    using sessions::Value;
    Value::Object out{{"model", Value(std::string(model))},
                      {"width", Value(layout.imageWidth)},
                      {"height", Value(layout.imageHeight)}};
    const Value map = toValue(hitMap(layout, distance));
    for (const auto& member : *map.members()) out.push_back(member);
    out.push_back({"lcd", toValue(lcd)});
    Value::Array switches;
    for (std::size_t i = 0; i < layout.switchCount; ++i) {
        const FaceplateSwitch& s = layout.switches[i];
        Value::Array positions;
        for (std::size_t p = 0; p < s.positionCount; ++p) {
            const SwitchPicture& at = s.positions[p];
            positions.push_back(Value(Value::Object{{"position", Value(std::string(at.position))},
                                                    {"overlay", Value(std::string(at.overlay ? at.overlay : ""))}}));
        }
        switches.push_back(Value(Value::Object{{"name", Value(std::string(s.name))},
                                               {"x", Value(s.x)},
                                               {"y", Value(s.y)},
                                               {"w", Value(s.w)},
                                               {"h", Value(s.h)},
                                               {"positions", Value(std::move(positions))}}));
    }
    out.push_back({"switches", Value(std::move(switches))});
    return Value(std::move(out));
}

} // namespace calcu::shell
