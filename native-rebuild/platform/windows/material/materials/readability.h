#pragma once

// Shared by the liquid and frosted shaders. Work on the final sampled colour
// rather than the wallpaper's average or the system theme: a light patch can
// hide text even on a predominantly dark desktop. Keep authored foregrounds
// and their opacity unchanged. In the body, leave already readable pixels
// untouched on an already dark/light scene; smoothly compress the remaining
// tonal range in linear light or lift dark ones towards
// neutral light. A small edge band retains the optical rim.
#define LUME_GLASS_READABILITY_HLSL \
    "float3 readableLinear(float3 srgb) {\n" \
    "  return lerp(srgb / 12.92, pow((srgb + 0.055) / 1.055, 2.4), step(0.04045, srgb));\n" \
    "}\n" \
    "float3 readableDisplay(float3 linearRgb) {\n" \
    "  linearRgb = saturate(linearRgb);\n" \
    "  return lerp(linearRgb * 12.92, 1.055 * pow(linearRgb, 1.0 / 2.4) - 0.055, step(0.0031308, linearRgb));\n" \
    "}\n" \
    "float3 readableBody(float3 colour, float inside, float dpi, float4 readability) {\n" \
    "  [branch] if (readability.z < 0.5) return colour;\n" \
    "  float weight = smoothstep(2.0, 8.0, inside / max(dpi, 0.5));\n" \
    "  if (weight <= 0.0) return colour;\n" \
    "  float3 linearRgb = readableLinear(saturate(colour));\n" \
    "  float luma = dot(linearRgb, float3(0.2126, 0.7152, 0.0722));\n" \
    "  // The interior targets an sRGB ~72 neutral background for light ink.\n" \
    "  // A soft knee preserves detail in bright photos instead of clipping them.\n" \
    "  float darkTarget = min(luma, 0.03 + max(luma - 0.03, 0.0) * (0.035 / 0.97));\n" \
    "  float lightTarget = max(luma, 0.60 + luma * 0.25);\n" \
    "  float3 safe = readability.y > 0.5 ? linearRgb * (darkTarget / max(luma, 0.0001))\n" \
    "      : lerp(linearRgb, 1.0, saturate((lightTarget - luma) / max(1.0 - luma, 0.0001)));\n" \
    "  return lerp(colour, readableDisplay(safe), weight);\n" \
    "}\n"
