#version 440

QC_BRUSH

uniform color textColor = "#000000";
uniform color glowColor = "#ff9900";

// The glow reaches outside of the glyphs, so the brush sets the coverage
// itself.
void main()
{
    const vec2 pos = qc_canvasPosition;
    float a = 0.3 * sin(0.025 * pos.x + 0.8 * qc_time);
    vec4 glow = glowColor + vec4(0.0, a, 0.0, 0.0) * glowColor.a;
    float a1 = 0.2 + 0.2 * sin(0.1 * pos.y + 0.01 * pos.x - 2.5 * qc_time);
    // The raw signed distance field allows drawing outside of the glyph outline.
    float fontAlpha = qc_sdfFontAlphaRaw();
    vec4 f1 = glow * smoothstep(a1, qc_fontAlphaMin + a1, fontAlpha);
    vec4 f2 = textColor * smoothstep(qc_fontAlphaMin, qc_fontAlphaMax, fontAlpha);
    fragColor = mix(f1, f2, f2.a);
    qc_coverage = 1.0;
}
