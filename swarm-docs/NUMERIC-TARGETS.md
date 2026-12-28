# Numeric Lookdev Target Sheet (from IG refs)

Luminance = Rec.709 on 0-255 sRGB. Predicates:
- warm: `R>G*1.15 && G>B*1.2 && R>60`
- cold: `B>R*1.15 && B>40`
- loose teal: `G>R*1.25 && B>R*1.4 && G>45`
- **strict cyan ice**: `G>R*1.25 && B>R*1.4 && G>B*0.85 && G>45` (loose teal falsely counts blue snow)
- snow: `min(R,G,B)>140`

## Global

| Frame | L mean | p10 | p90 | %<12 | %>250 | B/R | warm% | cold% | strict-teal% |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| ref1 (courtyard) | 43.7 | 15.1 | 82.0 | 5.45 | 0.00 | 1.09 | 10.56 | 34.64 | 0.17 |
| ref2 (ridge lamp) | 55.2 | 17.2 | 119.5 | 2.30 | 0.00 | 1.22 | 0.26 | 30.12 | 1.91 |
| ref3 (ridge pair) | 48.4 | 11.6 | 122.7 | 11.08 | 0.00 | 1.41 | 0.20 | 29.95 | 2.76 |
| v10_court | 49.5 | 27.6 | 83.4 | 0.08 | 0.04 | 1.58 | 1.76 | 76.85 | 0.01 |
| v10_ridge_t2 | 58.9 | 30.6 | 103.6 | 0.00 | 0.00 | 2.37 | 0.00 | 99.56 | 0.03 |
| ridge_lamp_walk10 | 79.3 | 31.8 | 128.1 | 0.00 | 3.55 | 1.90 | 0.04 | 95.02 | 0.03 |

## Feature targets
- **ref1 fire warm pool**: warm component 9.15% frame, bbox norm `(0.284,0.479)-(0.629,0.977)`, radius ~0.23W; radial warm density r<60:81%, r<90:78%, r<120:64%, r<150:48%. Native v10: 0.54%, radius ~0.11W, r<30:36%, r<60:13%, r<90:7%. Flame hue already matches R/B 1.87 vs 1.91 → enlarge warm ground bounce, not flame color.
- **ref1 dark arch silhouette**: upper-half L<25 = 41.0%, L<35 = 65.4%; native court upper-half L<25 = 9.4%.
- **ref1 hero**: bbox norm x .553 y .428 w .104 h .475; red scarf norm `(0.553..0.620, 0.498..0.567)` streaming LEFT.
- **ref2/ref3 headlamp**: warm-bright L>150 R>.95B centroid norm `(0.505,0.469)` / `(0.716,0.556)`; extent 4.48% / 2.44% frame; R/B of bright pixels 1.13 / 1.04 (warm white); p99 195-218; %>250 = 0.00%.
- **ref2/ref3 strict cyan ice wall**: BR quadrant 8.43% / 10.66% (full 1.91% / 2.76%); native ridge BR 0.06-0.10%.
- **Blizzard**: elongated bright features per 100x100px ref 1.4-1.7 vs native 0.3-0.4; local-contrast bright specks 2.5-2.9% vs 0.6%.

## Top 5 ranked gaps
1. Warm amber pool ~6x too small (10.56% -> 1.76%, radius 0.23W -> 0.11W).
2. Deep blacks missing (p10 15.1 -> 27.6; %<12 5.45% -> 0.08%; upper L<25 41% -> 9.4%).
3. Ridge blue cast ~3x too strong (cold 99.56% vs 30%; B/R 2.37 vs 1.22).
4. True cyan ice wall effectively absent (BR 8-11% vs 0.06-0.10%).
5. Blizzard density ~4x too low + headlamp v10 clipped 3.55% and cold (v11 cone fix addresses clipping).

## Acceptance gates for round 12
- courtyard warm% >= 6, p10 <= 20, %<12 2-6, %>250 < 0.3
- ridge p10 <= 22, cold% < 70, B/R <= 1.6, strict cyan BR >= 5, %>250 < 0.3
- blizzard features/100px >= 0.9, headlamp beam R/B >= 1.02
- no smooth white ellipses, no clipped white cone blob, footprints readable
