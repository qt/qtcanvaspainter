#version 440

QC_BRUSH

QC_UNIFORMS {
    vec4 textColor;
};

void main()
{
    const vec2 pos = qc_canvasPosition;
    float a = 0.3 * sin(0.025 * pos.x + 0.8 * qc_time);
    vec4 color1 = vec4(1.0, 0.6 + a, 0.0, 1.0);
    vec4 color2 = textColor;
    float a1 = 0.2 + 0.2 * sin(0.1 * pos.y + 0.01 * pos.x - 2.5 * qc_time);
    float fontAlpha = qc_sdfFontAlphaRaw();
    vec4 f1 = color1 * smoothstep(a1, qc_fontAlphaMin + a1, fontAlpha);
    vec4 f2 = color2 * smoothstep(qc_fontAlphaMin, qc_fontAlphaMax, fontAlpha);
    fragColor = mix(f1, f2, f2.a);
    // The glow reaches outside of the glyphs
    qc_coverage = 1.0;
}
