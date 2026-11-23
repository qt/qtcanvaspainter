#version 440

QC_BRUSH

uniform sampler2D source;

void main()
{
    fragColor = texture(source, qc_objectPosition);
}
