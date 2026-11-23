#version 440

QC_BRUSH

// The tangent in red and green, across the stroke in blue
void main()
{
    fragColor = vec4(qc_strokeTangent * 0.5 + 0.5, qc_strokeAcross * 0.5 + 0.5, 1.0);
}
