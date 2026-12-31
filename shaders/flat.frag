#version 330 core

in vec3 vWorldPos;

uniform vec3 uLightDir;  // world-space direction toward the light source
uniform vec3 uColor;     // base surface colour
uniform int  uIsSurface; // 1 = table felt (pockets + blob shadows), 0 = cushion rail
uniform float uPocketR;
uniform float uBallR;
uniform vec2 uPockets[6];
uniform vec3 uBallPos[16]; // y < 0 marks pocketed/inactive ball
uniform int  uHasBalls;

out vec4 FragColor;

void main()
{
    vec3 N = normalize(cross(dFdx(vWorldPos), dFdy(vWorldPos)));
    if (!gl_FrontFacing) {
        N = -N;
    }
    vec3 L = normalize(uLightDir);

    float ambient = 0.30;
    float diffuse = max(dot(N, L), 0.0);
    vec3 baseColor = uColor;

    if (uIsSurface == 1) {
        // Subtle procedural felt grain so the surface reads as cloth rather than a flat quad.
        float grain = sin(vWorldPos.x * 110.0) * sin(vWorldPos.z * 110.0) * 0.015;
        baseColor *= (1.0 + grain);

        // Soft blob shadow beneath every active ball.
        if (uHasBalls == 1 && uBallR > 0.0) {
            float shadow = 1.0;
            for (int i = 0; i < 16; ++i) {
                if (uBallPos[i].y < 0.0) { continue; }
                vec2 d = vWorldPos.xz - uBallPos[i].xz;
                float dist = length(d);
                float ballShadow = smoothstep(uBallR * 0.35, uBallR * 1.45, dist);
                shadow = min(shadow, mix(0.45, 1.0, ballShadow));
            }
            baseColor *= shadow;
        }

        // Six table pockets (4 corners + 2 side pockets) — cut true holes through the felt.
        if (uPocketR > 0.0) {
            for (int i = 0; i < 6; ++i) {
                float dist = length(vWorldPos.xz - uPockets[i]);
                if (dist < uPocketR) {
                    discard;
                } else if (dist < uPocketR * 1.12) {
                    float rim = smoothstep(uPocketR, uPocketR * 1.12, dist);
                    baseColor *= mix(0.55, 1.0, rim);
                }
            }
        }
    } else {
        // Subtle wood-grain bands along cushion rails.
        float grain = sin(vWorldPos.y * 90.0 + sin(vWorldPos.x * 3.0 + vWorldPos.z * 3.0) * 2.0);
        baseColor *= (0.94 + 0.06 * grain);
    }

    vec3 color = baseColor * (ambient + diffuse * 0.85);
    FragColor = vec4(color, 1.0);
}
