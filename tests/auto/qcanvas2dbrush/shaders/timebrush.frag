#version 440

QC_BRUSH

void main()
{
    fragColor = vec4(1.0, 0.5 + 0.5 * sin(qc_time), 0.0, 1.0);
}
