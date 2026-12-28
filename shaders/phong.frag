#version 330 core

in vec3 vWorldPos;    // interpolated world-space position from the vertex shader
in vec3 vNormal;      // interpolated world-space normal from the vertex shader
in vec3 vLocalNormal; // interpolated object-space normal — drives decal UV so the disc rolls with the ball
in vec3 vLocalPos;    // interpolated object-space position — drives stripe band so it rolls with the ball

uniform vec3 uCameraPos;    // world-space eye position — used to compute the view direction for specular reflection
uniform vec3 uLightDir;     // world-space direction pointing toward the light source (not the surface) — kept as a directional light so shadows are uniform across the table
uniform vec3 uColor;    // base diffuse colour of the ball, used when no texture is bound
uniform int  uIsStripe; // 1 for striped balls (9–15), 0 for cue and solids (0–8)
uniform sampler2D uTexture; // ball face texture containing the number label on a white disc

out vec4 FragColor; // final RGBA colour written to the framebuffer

void main()
{
    vec3 N = normalize(vNormal);
    vec3 L = normalize(uLightDir);
    vec3 V = normalize(uCameraPos - vWorldPos);
    vec3 R = reflect(-L, N);

    float ambient  = 0.15;
    float diffuse  = max(dot(N, L), 0.0);
    float specular = pow(max(dot(R, V), 0.0), 64.0);

    // Decal projection in object space: the disc is painted onto the ball's local +Y hemisphere
    // and rotates with the ball as it rolls. Using the local normal means the number follows
    // the ball's orientation rather than always sitting at the world-space top.
    vec3 baseColor = uColor;
    if (uIsStripe == 1) {
        // Object-space equatorial stripe band with white polar caps so the stripe rolls with the ball.
        float capMask = smoothstep(0.46, 0.50, abs(vLocalPos.y));
        baseColor = mix(uColor, vec3(0.97), capMask);
    }

    vec3 localN = normalize(vLocalNormal);
    vec2 decalUV = localN.xz + 0.5;
    float facing = localN.y;
    if (facing > 0.0 && decalUV.x >= 0.0 && decalUV.x <= 1.0 &&
                         decalUV.y >= 0.0 && decalUV.y <= 1.0) {
        vec4 texSample = texture(uTexture, decalUV);
        // Fade the decal out near the equator so there is no hard edge
        float decalAlpha = texSample.a * clamp(facing * 4.0, 0.0, 1.0);
        baseColor = mix(baseColor, texSample.rgb, decalAlpha);
    }

    vec3 color = baseColor * (ambient + diffuse * 0.75) + vec3(specular * 0.6);
    FragColor = vec4(color, 1.0);
}
