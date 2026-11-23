#version 440

QC_BRUSH

void main()
{
    float a = 0.6 + 0.2 * sin(0.1 * qc_canvasPosition.x + 4.0 * qc_time);
    fragColor = vec4(a, a, a, 1.0);
}
