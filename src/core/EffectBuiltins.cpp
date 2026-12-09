#include "Effect.h"

namespace zedit {

static ParamDef num(const char* name, const char* label, double def, double min, double max)
{
    ParamDef p;
    p.name = QString::fromLatin1(name);
    p.label = QString::fromLatin1(label);
    p.type = ParamType::Number;
    p.defaultValue = def;
    p.min = min;
    p.max = max;
    return p;
}

static ParamDef colorParam(const char* name, const char* label, const char* color)
{
    ParamDef p;
    p.name = QString::fromLatin1(name);
    p.label = QString::fromLatin1(label);
    p.type = ParamType::Color;
    p.defaultColor = QString::fromLatin1(color);
    return p;
}

static ParamDef pointParam(const char* name, const char* label, double x, double y)
{
    ParamDef p;
    p.name = QString::fromLatin1(name);
    p.label = QString::fromLatin1(label);
    p.type = ParamType::Point;
    p.defaultValue = x;
    p.defaultColor = QString::number(y);
    return p;
}

static ParamDef boolParam(const char* name, const char* label, bool def)
{
    ParamDef p;
    p.name = QString::fromLatin1(name);
    p.label = QString::fromLatin1(label);
    p.type = ParamType::Bool;
    p.defaultValue = def ? 1.0 : 0.0;
    return p;
}

static ParamDef enumParam(const char* name, const char* label, QStringList values)
{
    ParamDef p;
    p.name = QString::fromLatin1(name);
    p.label = QString::fromLatin1(label);
    p.type = ParamType::Enum;
    p.enumValues = std::move(values);
    return p;
}

static void addTransformParams(EffectDef& def)
{
    def.params = {
        pointParam("position", "Position", 0, 0),
        num("scale", "Scale (%)", 100, 0, 10000),
        num("rotation", "Rotation (deg)", 0, -3600, 3600),
        pointParam("anchor", "Anchor", 0, 0),
        num("skew", "Skew", 0, -85, 85),
        num("opacity", "Opacity (%)", 100, 0, 100),
    };
}

void EffectRegistry::registerBuiltins()
{
    {
        EffectDef d;
        d.id = QStringLiteral("transform");
        d.label = QStringLiteral("Transform");
        d.category = QStringLiteral("distort");
        d.shader = QStringLiteral("transform");
        addTransformParams(d);
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("blur-gaussian");
        d.label = QStringLiteral("Gaussian Blur");
        d.category = QStringLiteral("blur");
        d.shader = QStringLiteral("blur_gaussian");
        d.params = {
            num("radius", "Radius (px)", 8, 0, 500),
            num("iterations", "Quality", 2, 1, 4),
            boolParam("horizontal", "Horizontal & Vertical", true),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("blur-motion");
        d.label = QStringLiteral("Motion Blur");
        d.category = QStringLiteral("blur");
        d.shader = QStringLiteral("blur_motion");
        d.params = {
            num("angle", "Angle (deg)", 0, -180, 180),
            num("length", "Length (px)", 20, 0, 500),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("blur-radial");
        d.label = QStringLiteral("Radial Blur");
        d.category = QStringLiteral("blur");
        d.shader = QStringLiteral("blur_radial");
        d.params = {
            num("amount", "Amount", 20, 0, 200),
            pointParam("center", "Center", 50, 50),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("glow");
        d.label = QStringLiteral("Glow");
        d.category = QStringLiteral("stylize");
        d.shader = QStringLiteral("glow");
        d.params = {
            num("radius", "Radius (px)", 16, 0, 300),
            num("intensity", "Intensity", 1, 0, 5),
            colorParam("color", "Color", "#ffffff"),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("drop-shadow");
        d.label = QStringLiteral("Drop Shadow");
        d.category = QStringLiteral("stylize");
        d.shader = QStringLiteral("drop_shadow");
        d.params = {
            pointParam("offset", "Offset", 8, 8),
            num("radius", "Softness (px)", 8, 0, 200),
            num("strength", "Strength", 1, 0, 3),
            colorParam("color", "Color", "#ff000000"),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("stroke");
        d.label = QStringLiteral("Stroke / Outline");
        d.category = QStringLiteral("stylize");
        d.shader = QStringLiteral("stroke");
        d.params = {
            num("width", "Width (px)", 4, 0, 100),
            colorParam("color", "Color", "#ffffffff"),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("color-correct");
        d.label = QStringLiteral("Color Correction");
        d.category = QStringLiteral("color");
        d.shader = QStringLiteral("color_correct");
        d.params = {
            num("exposure", "Exposure (stops)", 0, -4, 4),
            num("contrast", "Contrast", 0, -100, 100),
            num("saturation", "Saturation", 0, -100, 100),
            num("vibrance", "Vibrance", 0, -100, 100),
            num("temperature", "Temperature", 0, -100, 100),
            num("tint", "Tint", 0, -100, 100),
            num("gamma", "Gamma", 1, 0.1, 4),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("levels");
        d.label = QStringLiteral("Levels");
        d.category = QStringLiteral("color");
        d.shader = QStringLiteral("levels");
        d.params = {
            num("inBlack", "Input Black", 0, 0, 255),
            num("inWhite", "Input White", 255, 0, 255),
            num("gamma", "Gamma", 1, 0.1, 4),
            num("outBlack", "Output Black", 0, 0, 255),
            num("outWhite", "Output White", 255, 0, 255),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("curves");
        d.label = QStringLiteral("Curves");
        d.category = QStringLiteral("color");
        d.shader = QStringLiteral("curves");
        d.params = {
            num("r0", "Red Shadows", 0, 0, 255), num("r1", "Red Highlights", 255, 0, 255),
            num("g0", "Green Shadows", 0, 0, 255), num("g1", "Green Highlights", 255, 0, 255),
            num("b0", "Blue Shadows", 0, 0, 255), num("b1", "Blue Highlights", 255, 0, 255),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("lut");
        d.label = QStringLiteral("LUT (.cube)");
        d.category = QStringLiteral("color");
        d.shader = QStringLiteral("lut");
        d.params = {
            ParamDef{QStringLiteral("file"), QStringLiteral("LUT file"), ParamType::String, 0, 0, 0, {}, {}, true},
            num("intensity", "Intensity (%)", 100, 0, 100),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("chromatic-aberration");
        d.label = QStringLiteral("Chromatic Aberration");
        d.category = QStringLiteral("stylize");
        d.shader = QStringLiteral("chromatic_aberration");
        d.params = {
            num("amount", "Amount (px)", 5, 0, 100),
            num("angle", "Angle (deg)", 0, -180, 180),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("glitch");
        d.label = QStringLiteral("Glitch");
        d.category = QStringLiteral("stylize");
        d.shader = QStringLiteral("glitch");
        d.params = {
            num("intensity", "Intensity", 30, 0, 100),
            num("blockSize", "Block Size (px)", 20, 2, 200),
            num("seed", "Seed", 1, 0, 1000),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("vhs");
        d.label = QStringLiteral("VHS");
        d.category = QStringLiteral("stylize");
        d.shader = QStringLiteral("vhs");
        d.params = {
            num("aberration", "Aberration", 4, 0, 30),
            num("noise", "Noise", 20, 0, 100),
            num("scanlines", "Scanlines", 30, 0, 100),
            num("jitter", "Jitter", 10, 0, 100),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("pixelate");
        d.label = QStringLiteral("Pixelate");
        d.category = QStringLiteral("stylize");
        d.shader = QStringLiteral("pixelate");
        d.params = {num("size", "Cell Size (px)", 10, 1, 200)};
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("halftone");
        d.label = QStringLiteral("Halftone");
        d.category = QStringLiteral("stylize");
        d.shader = QStringLiteral("halftone");
        d.params = {
            num("size", "Dot Size (px)", 8, 2, 100),
            num("angle", "Angle (deg)", 15, 0, 90),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("noise-grain");
        d.label = QStringLiteral("Noise / Grain");
        d.category = QStringLiteral("stylize");
        d.shader = QStringLiteral("noise_grain");
        d.params = {
            num("amount", "Amount", 15, 0, 100),
            num("size", "Grain Size", 1, 1, 10),
            boolParam("monochrome", "Monochrome", true),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("wave");
        d.label = QStringLiteral("Wave Warp");
        d.category = QStringLiteral("warp");
        d.shader = QStringLiteral("wave");
        d.params = {
            num("amplitude", "Amplitude (px)", 10, 0, 300),
            num("wavelength", "Wavelength (px)", 100, 2, 1000),
            num("speed", "Phase Speed", 0, -10, 10),
            enumParam("direction", "Direction", {QStringLiteral("horizontal"), QStringLiteral("vertical")}),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("twist");
        d.label = QStringLiteral("Twist");
        d.category = QStringLiteral("warp");
        d.shader = QStringLiteral("twist");
        d.params = {
            num("angle", "Angle (deg)", 45, -720, 720),
            num("radius", "Radius (%)", 50, 1, 100),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("bulge");
        d.label = QStringLiteral("Bulge / Pinch");
        d.category = QStringLiteral("warp");
        d.shader = QStringLiteral("bulge");
        d.params = {
            num("amount", "Amount", 50, -100, 100),
            pointParam("center", "Center", 50, 50),
            num("radius", "Radius (%)", 50, 1, 100),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("lens-distortion");
        d.label = QStringLiteral("Lens Distortion");
        d.category = QStringLiteral("warp");
        d.shader = QStringLiteral("lens_distortion");
        d.params = {
            num("k1", "Distortion", 10, -100, 100),
            num("k2", "Quadratic", 0, -100, 100),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("wipe");
        d.label = QStringLiteral("Wipe");
        d.category = QStringLiteral("transition");
        d.shader = QStringLiteral("wipe");
        d.params = {
            num("progress", "Progress (%)", 0, 0, 100),
            num("angle", "Angle (deg)", 0, -180, 180),
            num("softness", "Edge Softness", 0, 0, 100),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("crossfade");
        d.label = QStringLiteral("Crossfade");
        d.category = QStringLiteral("transition");
        d.shader = QStringLiteral("crossfade");
        d.params = {
            num("progress", "Progress (%)", 0, 0, 100),
        };
        registerEffect(std::move(d));
    }
    {
        EffectDef d;
        d.id = QStringLiteral("echo");
        d.label = QStringLiteral("Echo / Trails");
        d.category = QStringLiteral("stylize");
        d.shader = QStringLiteral("echo");
        d.params = {
            num("decay", "Decay", 50, 0, 95),
            num("delayFrames", "Delay (frames)", 2, 1, 30),
            num("count", "Echoes", 4, 1, 16),
        };
        registerEffect(std::move(d));
    }
}

} // namespace zedit
