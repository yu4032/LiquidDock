package com.hellovoid.liquiddock;

import android.graphics.RuntimeShader;

import com.hellovoid.prismal.PrismalEdgeDecoration;
import com.hellovoid.prismal.PrismalHighlightProfile;
import com.hellovoid.prismal.PrismalIorLensPolicy;
import com.hellovoid.prismal.PrismalParams;
import com.hellovoid.prismal.PrismalRenderer;

import java.util.regex.Matcher;
import java.util.regex.Pattern;

/** Shared AGSL shader source conversion and uniform helpers for HWUI Prismal glass views. */
final class HwuiGlassShaderSupport {
    private static final Pattern TEXTURE_SAMPLE = Pattern.compile(
            "texture2D\\s*\\(\\s*(u_backgroundTexture|u_blurredTexture)"
                    + "\\s*,\\s*([A-Za-z_]\\w*)\\s*\\)");
    private static final Pattern FRAGMENT_OUTPUT = Pattern.compile(
            "gl_FragColor\\s*=\\s*vec4\\((.*?)\\);", Pattern.DOTALL);
    private static volatile String baselineAgslSource;
    private static volatile String decoratedAgslSource;

    private HwuiGlassShaderSupport() {}

    static String agslSource(boolean decorated) {
        String source = decorated ? decoratedAgslSource : baselineAgslSource;
        if (source != null) return source;
        synchronized (HwuiGlassShaderSupport.class) {
            source = decorated ? decoratedAgslSource : baselineAgslSource;
            if (source == null) {
                source = buildAgslSource(decorated);
                if (decorated) decoratedAgslSource = source;
                else baselineAgslSource = source;
            }
        }
        return source;
    }

    private static String buildAgslSource(boolean decorated) {
        String source = PrismalRenderer.workspaceHwuiProbeFragmentSource(decorated, false);
        source = source.replace("#extension GL_OES_standard_derivatives : enable", "");
        source = source.replace("precision highp float;", "");
        source = source.replace("uniform sampler2D u_backgroundTexture;",
                "uniform shader u_backgroundTexture;");
        source = source.replace("uniform sampler2D u_blurredTexture;",
                "uniform shader u_blurredTexture;");
        source = source.replace("varying vec2 v_screenTexCoord;", "");
        source = source.replace("varying vec2 v_shapeCoord;", "");

        // AGSL has no fragment derivatives. The source SDF is in logical pixels, so a
        // central one-pixel difference reproduces the original screen-space edge normal.
        source = source.replace("max(length(dFdx(pPx)), 0.5)", "1.0");
        source = source.replace("max(length(dFdy(pPx)), 0.5)", "1.0");
        source = source.replace("float edgeAa = max(fwidth(distMask), 0.75);", "");
        source = replaceExactlyOnce(source,
                "vec2 os4SdfGradient = vec2(\n"
                        + "            dFdx(distMask) / max(edgePixelStep.x, 1e-3),\n"
                        + "            -dFdy(distMask) / max(edgePixelStep.y, 1e-3));",
                "vec2 os4SdfGradient = vec2(\n"
                        + "            (sdRoundBox(pPx + vec2(1.0, 0.0), halfSz, crMask, u_sminSmoothing)\n"
                        + "                    - sdRoundBox(pPx - vec2(1.0, 0.0), halfSz, crMask, u_sminSmoothing)) * 0.5,\n"
                        + "            -(sdRoundBox(pPx + vec2(0.0, 1.0), halfSz, crMask, u_sminSmoothing)\n"
                        + "                    - sdRoundBox(pPx - vec2(0.0, 1.0), halfSz, crMask, u_sminSmoothing)) * 0.5);\n"
                        + "    float edgeAa = max(abs(os4SdfGradient.x) + abs(os4SdfGradient.y), 0.75);");

        Matcher samples = TEXTURE_SAMPLE.matcher(source);
        StringBuffer sampled = new StringBuffer(source.length() + 256);
        int sampleCount = 0;
        while (samples.find()) {
            String function = "u_backgroundTexture".equals(samples.group(1))
                    ? "sampleRaw" : "sampleBlurred";
            samples.appendReplacement(sampled,
                    Matcher.quoteReplacement(function + "(" + samples.group(2) + ")"));
            sampleCount++;
        }
        samples.appendTail(sampled);
        source = sampled.toString();
        if (sampleCount == 0 || source.contains("texture2D(")) {
            throw new IllegalStateException("Prismal texture sampling conversion incomplete; samples="
                    + sampleCount);
        }

        String chromaHelperName = source.contains("vec3 optical27SevenTap(")
                ? "optical27SevenTap" : null;
        if (chromaHelperName != null) {
            int helperStart = source.indexOf("vec3 " + chromaHelperName + "(");
            int helperEnd = source.indexOf("\n}", helperStart);
            if (helperEnd < 0) {
                throw new IllegalStateException("Prismal AGSL chromatic helper contract changed");
            }
            String signature = "vec3 " + chromaHelperName
                    + "(vec2 offset, vec2 push, float pinch) {";
            String helper = source.substring(helperStart, helperEnd + 2)
                    .replace(signature, "vec3 " + chromaHelperName
                            + "(vec2 offset, vec2 push, float pinch, vec2 screenUv) {")
                    .replace("backdropUv(v_screenTexCoord,", "backdropUv(screenUv,");
            source = source.substring(0, helperStart) + helper + source.substring(helperEnd + 2);
            source = source.replaceAll(
                    Pattern.quote(chromaHelperName)
                            + "\\(baseOffset,\\s*chromaPush,\\s*pinchMix\\)",
                    chromaHelperName + "(baseOffset, chromaPush, pinchMix, v_screenTexCoord)");
        }

        source = replaceExactlyOnce(source, "uniform vec2  u_resolution;",
                "uniform vec2  u_resolution;\n"
                        + "uniform vec2 uProbeRawScale;\n"
                        + "uniform vec2 uProbeBlurScale;\n"
                        + "uniform vec4 uProbeWallpaperTransform;\n"
                        + "uniform vec4 uProbeBounds;\n"
                        + "vec4 sampleRaw(vec2 uv) {\n"
                        + "    vec2 sampleUv = uv * uProbeWallpaperTransform.xy + uProbeWallpaperTransform.zw;\n"
                        + "    vec2 p = clamp(sampleUv, vec2(0.0), vec2(1.0)) * u_resolution * uProbeRawScale;\n"
                        + "    return vec4(u_backgroundTexture.eval(p));\n"
                        + "}\n"
                        + "vec4 sampleBlurred(vec2 uv) {\n"
                        + "    vec2 sampleUv = uv * uProbeWallpaperTransform.xy + uProbeWallpaperTransform.zw;\n"
                        + "    vec2 p = clamp(sampleUv, vec2(0.0), vec2(1.0)) * u_resolution * uProbeBlurScale;\n"
                        + "    return vec4(u_blurredTexture.eval(p));\n"
                        + "}");

        source = replaceExactlyOnce(source, "void main() {", """
                half4 main(float2 fragCoord) {
                    vec2 v_screenTexCoord = vec2(
                            fragCoord.x / u_resolution.x,
                            fragCoord.y / u_resolution.y);
                    vec2 center = (uProbeBounds.xy + uProbeBounds.zw) * 0.5;
                    vec2 v_shapeCoord = vec2(
                            (fragCoord.x - center.x) / u_glassSize.x,
                            -(fragCoord.y - center.y) / u_glassSize.y);
                """);

        source = source.replaceAll("\\bdiscard\\s*;", "return half4(0.0);");
        Matcher outputs = FRAGMENT_OUTPUT.matcher(source);
        StringBuffer returned = new StringBuffer(source.length());
        int outputCount = 0;
        while (outputs.find()) {
            String premultiplied = premultipliedAgslComponents(outputs.group(1));
            outputs.appendReplacement(returned,
                    Matcher.quoteReplacement("return half4(" + premultiplied + ");"));
            outputCount++;
        }
        outputs.appendTail(returned);
        source = returned.toString();
        source = source.replaceAll("\\breturn\\s*;", "");
        if (outputCount < 2 || source.contains("gl_FragColor")
                || source.contains("discard;") || source.contains("texture2D(")) {
            throw new IllegalStateException("Prismal GLSL to AGSL conversion incomplete; outputs="
                    + outputCount);
        }
        return source;
    }

    private static String premultipliedAgslComponents(String vec4Arguments) {
        int nesting = 0;
        int separator = -1;
        for (int i = 0; i < vec4Arguments.length(); i++) {
            char c = vec4Arguments.charAt(i);
            if (c == '(') nesting++;
            else if (c == ')') nesting--;
            else if (c == ',' && nesting == 0) {
                separator = i;
                break;
            }
        }
        if (separator <= 0 || separator >= vec4Arguments.length() - 1) {
            throw new IllegalStateException("Expected straight-alpha vec4 output: "
                    + vec4Arguments);
        }
        String rgb = vec4Arguments.substring(0, separator).trim();
        String alpha = vec4Arguments.substring(separator + 1).trim();
        return "(" + rgb + ") * (" + alpha + "), " + alpha;
    }

    private static String replaceExactlyOnce(String source, String expected, String replacement) {
        int first = source.indexOf(expected);
        if (first < 0 || source.indexOf(expected, first + expected.length()) >= 0) {
            throw new IllegalStateException("Prismal AGSL conversion contract changed: "
                    + expected.substring(0, Math.min(48, expected.length())));
        }
        return source.substring(0, first) + replacement + source.substring(first + expected.length());
    }

    static void setDecorationUniforms(
            RuntimeShader shader,
            PrismalEdgeDecoration decoration,
            float density,
            float minDimension) {
        shader.setFloatUniform("u_backlitWidthPx", decoration.backlitWidthDp * density);
        shader.setFloatUniform("u_backlitStrength", decoration.backlitStrength);
        shader.setFloatUniform("u_backlitSideStart", decoration.backlitSideStart());
        shader.setFloatUniform("u_backlitSideSpan", decoration.backlitSideSpan());
        shader.setFloatUniform("u_backlitViewportInsetPx", decoration.inkViewportInsetPx);
        shader.setFloatUniform("u_castShadowRadiusPx",
                decoration.effectiveShadowRadiusPx(density, minDimension));
        shader.setFloatUniform("u_castShadowLightFollow", decoration.shadowLightFollow);
        shader.setFloatUniform("u_castShadowOffsetYPx",
                decoration.effectiveShadowOffsetYPx(density, minDimension));
        shader.setFloatUniform("u_castShadowColor",
                decoration.shadowR, decoration.shadowG, decoration.shadowB, decoration.shadowA);
    }

    static void setMaterialUniforms(
            RuntimeShader shader,
            PrismalParams p,
            PrismalHighlightProfile h,
            float minGlassDimension,
            float[] invariants) {
        shader.setFloatUniform("u_refractionInset", p.refractionInsetPx);
        shader.setFloatUniform("u_sminSmoothing", p.sminSmoothingPx);
        shader.setFloatUniform("u_continuousCorners", p.continuousCorners ? 1f : 0f);
        shader.setFloatUniform("u_edgeRefractionFalloff", p.edgeRefractionFalloff);
        shader.setFloatUniform("u_ior", p.ior);
        shader.setFloatUniform("u_glassThickness", p.glassThicknessPx);
        shader.setFloatUniform("u_normalStrength", p.normalStrength);
        shader.setFloatUniform("u_displacementScale", p.displacementScale);
        shader.setFloatUniform("u_heightTransitionWidth", p.heightTransitionWidthPx);
        shader.setFloatUniform("u_lensDepthEffect", p.lensDepthEffect);
        shader.setFloatUniform("u_chromaticAberration", Math.max(0f, p.chromaticAberration));
        shader.setFloatUniform("u_dispersionR", p.dispersionR);
        shader.setFloatUniform("u_dispersionB", p.dispersionB);
        shader.setFloatUniform("u_vibrancy", p.vibrancy);
        shader.setFloatUniform("u_plainHighlight", p.plainHighlight);
        shader.setFloatUniform("u_liquidDome", p.liquidDome);
        shader.setFloatUniform("u_fresnelReflect", p.fresnelReflect);
        shader.setFloatUniform("u_brightness", p.brightness);
        shader.setFloatUniform("u_glassColor", p.tintR, p.tintG, p.tintB, p.tintA);
        shader.setFloatUniform("u_baseColor",
                p.baseColorR, p.baseColorG, p.baseColorB, p.baseColorA);
        shader.setFloatUniform("u_highlightWidth", p.highlightWidth);
        shader.setFloatUniform("u_os4EdgeWidthPx", p.os4EdgeWidthPx);
        shader.setFloatUniform("u_os4ReflectOffsetPx", p.os4ReflectOffsetPx);
        shader.setFloatUniform("u_os4ReflectionStrength", p.os4ReflectionStrength);
        shader.setFloatUniform("u_os4ReflectionLighten", p.os4ReflectionLighten);
        shader.setFloatUniform("u_os4DirectionalAngleRange", p.os4DirectionalAngleRange);
        shader.setFloatUniform("u_os4DirectionalIntensity", p.os4DirectionalIntensity);
        shader.setFloatUniform("u_os4DirectionalOppositeIntensity",
                p.os4DirectionalOppositeIntensity);
        shader.setFloatUniform("u_lightDir", p.lightDirX, p.lightDirY);
        shader.setFloatUniform("u_specular", p.specular);
        shader.setFloatUniform("u_shininess", p.shininess);
        shader.setFloatUniform("u_rimStrength", p.rimStrength);
        shader.setFloatUniform("u_shadowColor", p.shadowR, p.shadowG, p.shadowB, p.shadowA);
        shader.setFloatUniform("u_shadowSoftness", p.shadowSoftness);
        shader.setFloatUniform("u_causticIntensity", p.causticIntensity);
        shader.setFloatUniform("u_transmittance", p.transmittance);
        shader.setFloatUniform("u_backdropSampleScale", p.backdropScaleX, p.backdropScaleY);
        shader.setFloatUniform("u_parallaxScale", p.parallaxScale);
        shader.setFloatUniform("u_pressProgress", p.pressProgress);
        shader.setFloatUniform("u_backdropPinch", p.backdropPinch);
        shader.setFloatUniform("u_glowCenter", p.glowCenterX, p.glowCenterY);
        shader.setFloatUniform("u_glowStrength", p.glowStrength);
        shader.setIntUniform("u_showNormals", p.showNormals ? 1 : 0);
        shader.setIntUniform("u_useBlurredTexture", 1);

        PrismalRenderer.computeWorkspaceHwuiProbeInvariants(p, invariants);
        shader.setFloatUniform("u_invariantLightPrimary",
                invariants[0], invariants[1], invariants[2]);
        shader.setFloatUniform("u_invariantLightXY", invariants[3], invariants[4]);
        shader.setFloatUniform("u_invariantOs4LightDir",
                invariants[5], invariants[6], invariants[7]);
        shader.setFloatUniform("u_invariantFresnelR0", invariants[8]);
        shader.setFloatUniform("u_invariantShadowExtent", invariants[9]);

        shader.setFloatUniform("u_lensRefractionPx",
                calculateLensRefractionPx(p, minGlassDimension));

        shader.setFloatUniform("u_componentSkyHaze", h.skyHaze ? 1f : 0f);
        shader.setFloatUniform("u_componentSpecular", h.specular ? 1f : 0f);
        shader.setFloatUniform("u_componentLitRim", h.litRim ? 1f : 0f);
        shader.setFloatUniform("u_componentOppositeRim", h.oppositeRim ? 1f : 0f);
        shader.setFloatUniform("u_componentCornerRim", h.cornerRim ? 1f : 0f);
        shader.setFloatUniform("u_componentFaceSheen", h.faceSheen ? 1f : 0f);
        shader.setFloatUniform("u_componentPlainHighlight", h.plainHighlight ? 1f : 0f);
        shader.setFloatUniform("u_componentCaustics", h.caustics ? 1f : 0f);
        shader.setFloatUniform("u_componentPressGlow", h.pressGlow ? 1f : 0f);
        shader.setFloatUniform("u_os4EdgeEnabled", h.os4Edge ? 1f : 0f);
    }

    private static float calculateLensRefractionPx(PrismalParams p, float minGlassDimension) {
        float domeBoost = 1f + 0.55f * Math.max(0f, Math.min(2f, p.liquidDome));
        float refractionHeight = p.heightTransitionWidthPx * domeBoost;
        float lensPx = refractionHeight * 2f * p.displacementScale * p.lensRefractionScale
                * PrismalIorLensPolicy.relativeBend(p.ior);
        return Math.max(0f, Math.min(lensPx, Math.max(4f, minGlassDimension * 0.85f)));
    }
}
