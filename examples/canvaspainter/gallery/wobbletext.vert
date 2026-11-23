#version 440

QC_BRUSH

// Wobbles the text vertically, by a tenth of its height
void main()
{
    qc_position.y += 0.1 * qc_bounds.w * sin(qc_time + 0.02 * qc_position.x);
}
