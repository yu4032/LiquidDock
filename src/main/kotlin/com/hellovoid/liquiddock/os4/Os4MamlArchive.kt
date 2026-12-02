package com.hellovoid.liquiddock.os4

import org.w3c.dom.Document
import org.w3c.dom.Element
import org.w3c.dom.Node
import org.xml.sax.InputSource
import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.io.InputStream
import java.io.OutputStream
import java.io.StringReader
import java.util.zip.ZipEntry
import java.util.zip.ZipFile
import java.util.zip.ZipOutputStream
import javax.xml.XMLConstants
import javax.xml.parsers.DocumentBuilderFactory
import javax.xml.transform.OutputKeys
import javax.xml.transform.TransformerFactory
import javax.xml.transform.dom.DOMSource
import javax.xml.transform.stream.StreamResult

/** Secure, bounded MAML archive inspection and rewrite helpers. */
internal object Os4MamlArchive {
    const val MAX_ARCHIVE_BYTES = 128L * 1024L * 1024L
    const val MAX_TOTAL_UNCOMPRESSED = 256L * 1024L * 1024L
    const val MAX_MANIFEST_BYTES = 4 * 1024 * 1024
    const val MAX_XML_NODES = 8192
    private const val MAX_ZIP_ENTRIES = 8192

    private val renderedTags = setOf(
        "Group", "Layer", "Image", "Text", "Rectangle", "Circle", "Arc", "Line",
        "Button", "ImageNumber", "Time", "DateTime", "ProgressBar", "Number",
        "List", "LinearLayout", "FrameLayout", "VirtualScreen", "WebView", "Video",
        "BitmapFont", "BitmapText", "Slider", "CheckBox", "RadioButton", "MusicControl",
        "Array",
    )
    private val logicTags = setOf(
        "VariableBinders", "Binders", "Commands", "Triggers", "Variables", "VariableUpdater",
        "Animations", "Animation", "Transition", "Position", "Size", "Alpha", "Rotation",
        "Scale", "Touch", "Command", "IntentCommand", "FolmeCommand", "VariableCommand",
    )

    data class NodeInfo(
        val name: String,
        val tag: String,
        val className: String,
        val hierarchyPath: String,
        val componentType: String,
        val renderOrdinal: Int,
        val depth: Int,
        val areaRatio: Float,
        val effectiveZ: Float = Float.NaN,
    ) {
        fun selector(owner: String): String = listOf(
            "M2", owner, name, className, hierarchyPath,
        ).joinToString("\t")

        fun catalog(owner: String, label: String = ""): String = listOf(
            "M2", owner, name, className, hierarchyPath, label.takeIf(::isSafeField).orEmpty(), componentType,
            renderOrdinal.toString(), depth.toString(), areaRatio.toString(), effectiveZ.toString(),
        ).joinToString("\t")
    }

    data class Inspection(val nodes: List<NodeInfo>, val productId: String)

    fun inspect(zip: FileLike, owner: String): Inspection {
        require(zip.length <= MAX_ARCHIVE_BYTES) { "MAML ZIP exceeds 128 MiB" }
        ZipFile(zip.file).use { archive ->
            var entryCount = 0
            var total = 0L
            var manifest: ZipEntry? = null
            val entries = archive.entries()
            while (entries.hasMoreElements()) {
                val entry = entries.nextElement()
                entryCount++
                require(entryCount <= MAX_ZIP_ENTRIES) { "MAML ZIP has too many entries" }
                require(!entry.name.startsWith("/") &&
                    !entry.name.split('/').any { it == ".." || it == "." }) {
                    "Unsafe entry in MAML ZIP"
                }
                require(entry.size >= 0) { "Unknown ZIP entry size" }
                total += entry.size
                require(total <= MAX_TOTAL_UNCOMPRESSED) { "MAML ZIP expands beyond 256 MiB" }
                if (entry.name == "manifest.xml") {
                    require(manifest == null) { "Duplicate manifest.xml" }
                    manifest = entry
                }
            }
            val manifestEntry = requireNotNull(manifest) { "MAML ZIP has no manifest.xml" }
            require(manifestEntry.size in 1..MAX_MANIFEST_BYTES.toLong()) { "Invalid manifest size" }
            val bytes = archive.getInputStream(manifestEntry).use { it.readBounded(MAX_MANIFEST_BYTES) }
            val document = parseManifest(bytes)
            val product = document.documentElement.getAttribute("productId")
                .ifBlank { owner.substringAfter(':').substringBeforeLast(':') }
            require(product.isNotBlank() && isSafeField(product)) { "Missing or invalid MAML product id" }
            val nodes = ArrayList<NodeInfo>()
            val nodeCounter = intArrayOf(0)
            walkRendered(document.documentElement, "os4xml", nodes, nodeCounter,
                Os4MamlMetadata(document.documentElement), 0)
            require(nodeCounter[0] <= MAX_XML_NODES) { "MAML manifest has too many XML nodes" }
            return Inspection(nodes, product)
        }
    }

    /** Applies exact source-tree paths and optionally adds native glass, always starting at source. */
    fun rewrite(
        source: FileLike,
        output: FileLike,
        selectedPaths: Set<String>,
        addGlass: Boolean,
        whitePaths: Set<String> = emptySet(),
    ): Boolean {
        require(source.length <= MAX_ARCHIVE_BYTES) { "MAML ZIP exceeds 128 MiB" }
        ZipFile(source.file).use { archive ->
            var total = 0L
            var count = 0
            val allEntries = ArrayList<ZipEntry>()
            var manifest: ZipEntry? = null
            val enumeration = archive.entries()
            while (enumeration.hasMoreElements()) {
                val entry = enumeration.nextElement()
                count++
                require(count <= MAX_ZIP_ENTRIES) { "MAML ZIP has too many entries" }
                require(!entry.name.startsWith("/") &&
                    !entry.name.split('/').any { it == ".." || it == "." }) {
                    "Unsafe entry in MAML ZIP"
                }
                require(entry.size >= 0) { "Unknown ZIP entry size" }
                total += entry.size
                require(total <= MAX_TOTAL_UNCOMPRESSED) { "MAML ZIP expands beyond 256 MiB" }
                allEntries.add(entry)
                if (entry.name == "manifest.xml") {
                    require(manifest == null) { "Duplicate manifest.xml" }
                    manifest = entry
                }
            }
            val manifestEntry = requireNotNull(manifest) { "MAML ZIP has no manifest.xml" }
            require(manifestEntry.size in 1..MAX_MANIFEST_BYTES.toLong()) { "Invalid manifest size" }
            val document = parseManifest(
                archive.getInputStream(manifestEntry).use { it.readBounded(MAX_MANIFEST_BYTES) },
            )
            var changed = applySelections(document.documentElement, selectedPaths, whitePaths)
            if (addGlass) changed = ensureGlass(document) || changed
            if (addGlass || selectedPaths.isNotEmpty() || whitePaths.isNotEmpty()) {
                changed = clearFullSizeBackgroundCornerRadius(document.documentElement) || changed
            }
            if (!changed) return false
            val manifestBytes = serializeManifest(document)

            ZipOutputStream(output.file.outputStream().buffered()).use { out ->
                var copiedUncompressed = manifestBytes.size.toLong()
                for (entry in allEntries) {
                    val replacement = ZipEntry(entry.name).apply {
                        time = entry.time
                        comment = entry.comment
                        extra = entry.extra
                        if (entry.method == ZipEntry.STORED) {
                            size = if (entry.name == "manifest.xml") manifestBytes.size.toLong() else entry.size
                            compressedSize = size
                            crc = if (entry.name == "manifest.xml") crc32(manifestBytes) else entry.crc
                            method = ZipEntry.STORED
                        } else method = ZipEntry.DEFLATED
                    }
                    out.putNextEntry(replacement)
                    if (entry.isDirectory) {
                        // Directory entries carry no payload.
                    } else if (entry.name == "manifest.xml") {
                        out.write(manifestBytes)
                    } else {
                        archive.getInputStream(entry).use { input ->
                            copiedUncompressed += input.copyBoundedTo(out, MAX_TOTAL_UNCOMPRESSED - copiedUncompressed)
                        }
                    }
                    out.closeEntry()
                }
            }
            return true
        }
    }

    fun productIdFromPath(path: String): String? {
        val root = path.substringBeforeLast('/')
        val relative = root.substringAfter("/maml/res/", "")
        if (relative.isEmpty()) return null
        val parts = relative.split('/').filter(String::isNotBlank)
        val candidates = parts.filterNot { it == "0" || it == "1" }
        return candidates.lastOrNull()?.takeIf(::isSafeField)
    }

    fun isRenderedTag(tag: String): Boolean = tag in renderedTags

    private fun clearFullSizeBackgroundCornerRadius(root: Element): Boolean {
        var changed = false
        val rects = root.getElementsByTagName("Rectangle")
        for (i in 0 until rects.length) {
            val el = rects.item(i) as? Element ?: continue
            val cr = el.getAttribute("cornerRadius").trim()
            if (cr.isEmpty() || cr == "0" || cr == "0.0") continue
            val x = el.getAttribute("x").trim()
            val y = el.getAttribute("y").trim()
            if (x.isNotEmpty() && x != "0" && x != "0.0") continue
            if (y.isNotEmpty() && y != "0" && y != "0.0") continue
            val w = (el.getAttribute("w").ifBlank { el.getAttribute("width") }).lowercase()
            val h = (el.getAttribute("h").ifBlank { el.getAttribute("height") }).lowercase()
            val fullW = w.contains("#widget_width") || w.contains("#view_width") ||
                w.contains("#viewwidth") || w.contains("#screen_width")
            val fullH = h.contains("#widget_height") || h.contains("#view_height") ||
                h.contains("#viewheight") || h.contains("#screen_height")
            if (fullW && fullH) {
                el.setAttribute("cornerRadius", "0")
                changed = true
            }
        }
        return changed
    }

    fun extractDescriptionTitle(bytes: ByteArray): String = runCatching {
        if (bytes.isEmpty() || bytes.size > MAX_MANIFEST_BYTES) return@runCatching ""
        val doc = parseManifest(bytes)
        val titles = doc.documentElement.getElementsByTagName("title")
        if (titles.length == 0) return@runCatching ""
        titles.item(0).textContent?.trim().orEmpty().takeIf(::isSafeField).orEmpty()
    }.getOrDefault("")

    private fun parseManifest(bytes: ByteArray): Document {
        val declarationProbe = String(bytes, Charsets.ISO_8859_1).replace("\u0000", "").uppercase()
        require("<!DOCTYPE" !in declarationProbe && "<!ENTITY" !in declarationProbe) {
            "DOCTYPE and entity declarations are not allowed in MAML manifests"
        }
        val factory = DocumentBuilderFactory.newInstance().apply {
            isNamespaceAware = true
            // Android Harmony has no XInclude support and throws even for false.
            runCatching { isXIncludeAware = false }
            isExpandEntityReferences = false
            runCatching { setFeature(XMLConstants.FEATURE_SECURE_PROCESSING, true) }
            runCatching { setFeature("http://apache.org/xml/features/disallow-doctype-decl", true) }
            runCatching { setFeature("http://xml.org/sax/features/external-general-entities", false) }
            runCatching { setFeature("http://xml.org/sax/features/external-parameter-entities", false) }
            runCatching { setFeature("http://apache.org/xml/features/nonvalidating/load-external-dtd", false) }
            runCatching { setAttribute("http://javax.xml.XMLConstants/property/accessExternalDTD", "") }
            runCatching { setAttribute("http://javax.xml.XMLConstants/property/accessExternalSchema", "") }
        }
        val builder = factory.newDocumentBuilder().apply {
            setEntityResolver { _, _ -> throw SecurityException("External XML entity rejected") }
        }
        val doc = builder.parse(ByteArrayInputStream(bytes))
        var count = 0
        fun countNodes(node: Node, depth: Int = 0) {
            require(depth <= 128) { "MAML manifest is nested too deeply" }
            if (node.nodeType == Node.ELEMENT_NODE || node.nodeType == Node.TEXT_NODE || node.nodeType == Node.COMMENT_NODE) {
                count++
                require(count <= MAX_XML_NODES) { "MAML manifest has too many XML nodes" }
            }
            val children = node.childNodes
            for (i in 0 until children.length) countNodes(children.item(i), depth + 1)
        }
        countNodes(doc)
        return doc
    }

    private fun serializeManifest(document: Document): ByteArray {
        val transformerFactory = TransformerFactory.newInstance().apply {
            runCatching { setFeature(XMLConstants.FEATURE_SECURE_PROCESSING, true) }
            runCatching { setAttribute("http://javax.xml.XMLConstants/property/accessExternalDTD", "") }
            runCatching { setAttribute("http://javax.xml.XMLConstants/property/accessExternalStylesheet", "") }
        }
        val transformer = transformerFactory.newTransformer().apply {
            setOutputProperty(OutputKeys.ENCODING, "UTF-8")
            setOutputProperty(OutputKeys.OMIT_XML_DECLARATION, "no")
        }
        return ByteArrayOutputStream().use { output ->
            transformer.transform(DOMSource(document), StreamResult(output))
            output.toByteArray().also { require(it.size <= MAX_MANIFEST_BYTES) { "Rewritten manifest exceeds 4 MiB" } }
        }
    }

    private fun walkRendered(parent: Element, path: String, out: MutableList<NodeInfo>,
        count: IntArray, metadata: Os4MamlMetadata, depth: Int) {
        val children = parent.childNodes
        var elementIndex = 0
        for (i in 0 until children.length) {
            val child = children.item(i)
            if (child.nodeType != Node.ELEMENT_NODE) continue
            count[0]++
            require(count[0] <= MAX_XML_NODES) { "MAML manifest has too many XML nodes" }
            val element = child as Element
            val tag = elementTag(element)
            val childPath = "$path/$elementIndex"
            elementIndex++
            if (tag in logicTags || !isRenderedTag(tag)) continue
            val name = element.getAttribute("name").takeIf(::isSafeField).orEmpty()
            out += NodeInfo(name, tag, "${tag}ScreenElement", childPath, classify(tag),
                out.size, depth, metadata.areaRatio(element))
            walkRendered(element, childPath, out, count, metadata, depth + 1)
        }
    }

    private fun applySelections(root: Element, selectedPaths: Set<String>, whitePaths: Set<String>): Boolean {
        var changed = false
        fun visit(parent: Element, path: String) {
            val children = parent.childNodes
            var index = 0
            for (i in 0 until children.length) {
                val child = children.item(i)
                if (child.nodeType != Node.ELEMENT_NODE) continue
                val element = child as Element
                val childPath = "$path/$index"
                index++
                val tag = elementTag(element)
                if (tag in logicTags || !isRenderedTag(tag)) continue
                if (childPath in selectedPaths) {
                    if (element.getAttribute("visibility") != "0") {
                        element.setAttribute("visibility", "0")
                        changed = true
                    }
                } else if (childPath in whitePaths) {
                    // MAML text color and image tint are independent of the
                    // glass material and preserve the source alpha/geometry.
                    val attrs = when (tag) {
                        "Text", "DateTime" -> mapOf("color" to "#FFFFFFFF")
                        "Image" -> mapOf("tint" to "#FFFFFFFF", "tintmode" to "src_in")
                        else -> emptyMap()
                    }
                    for ((key, value) in attrs) {
                        if (element.getAttribute(key) != value) {
                            element.setAttribute(key, value)
                            changed = true
                        }
                    }
                }
                visit(element, childPath)
            }
        }
        visit(root, "os4xml")
        return changed
    }

    private const val CLOCK_GLASS_PARAMS =
        "ifelse(#__darkmode,0.5,ifelse(#isLightWallpaper,0.5,1)),1.00,0.00,1.00," +
        "0," +
        "ifelse(#__darkmode,3,2)," +
        "0,0," +
        "0,0.80," +
        "ifelse(#__darkmode,0.04,0.02)," +
        "0,0,0,0,0," +
        "ifelse(#__darkmode,0.8,1),ifelse(#__darkmode,1.5,1),1,36," +
        "ifelse(#__darkmode,2.2,ifelse(#isLightWallpaper,2.2,1.8)),80,200,1,0.8,-0.4,0.6,-0.8," +
        "ifelse(#__darkmode,2.4,1.4),ifelse(#__darkmode,1.6,0.8),1.4,0.85,3,0,0,0,0,0,0,0,0,0"

    private val CLOCK_GLASS_PARAMS_REFS = (0..41).joinToString(",") { "#ld_glass_params[$it]" }

    private fun ensureGlass(document: Document): Boolean {
        val root = document.documentElement
        val layers = findElements(root, "Layer")
        val allMaterials = layers.flatMap { directChildren(it, "MaterialToken") }
        // Skip widgets that natively already define GlassConfig.
        if (allMaterials.any { directChildren(it, "GlassConfig").isNotEmpty() }) {
            return false
        }
        val isSpecialShape = root.getAttribute("specialShapeWidget") == "1"
        var changed = false
        if (elementTag(root) == "Widget" && !isSpecialShape && root.getAttribute("supportBackgroundBlur") != "false") {
            root.setAttribute("supportBackgroundBlur", "false")
            changed = true
        }

        if (elementTag(root) == "Widget") {
            val updater = root.getAttribute("useVariableUpdater")
            val parts = updater.split(',').map { it.trim() }.filter { it.isNotEmpty() }
            if ("HyperMaterial" !in parts) {
                root.setAttribute("useVariableUpdater", (parts + "HyperMaterial").joinToString(","))
                changed = true
            }
            val existingVars = directChildren(root, "Var").map { it.getAttribute("name") }.toSet()
            val anchor = (0 until root.childNodes.length)
                .map { root.childNodes.item(it) }
                .firstOrNull { it.nodeType == Node.ELEMENT_NODE && isRenderedTag(elementTag(it as Element)) }
            fun addVar(name: String, attrName: String, attrValue: String) {
                if (name in existingVars) return
                val el = document.createElementNS(root.namespaceURI, "Var").apply {
                    setAttribute("name", name)
                    setAttribute(attrName, attrValue)
                    setAttribute("type", if (attrName == "values") "number[]" else "number")
                }
                if (anchor == null) root.appendChild(el) else root.insertBefore(el, anchor)
                changed = true
            }
            addVar("ld_glass_params", "values", CLOCK_GLASS_PARAMS)
            addVar("ld_glass_small_blur", "expression", "36")
            addVar("ld_glass_big_blur", "expression", "500")
        }

        fun disableSecondaryEffects(token: Element) {
            directChildren(token, "BloomStrokeConfig").forEach { cfg ->
                if (cfg.getAttribute("disableBloomStroke") != "1") {
                    cfg.setAttribute("disableBloomStroke", "1")
                    changed = true
                }
            }
            directChildren(token, "ColorBlendConfig").forEach { cfg ->
                if (cfg.getAttribute("disableBlend") != "1") {
                    cfg.setAttribute("disableBlend", "1")
                    changed = true
                }
            }
        }

        fun ensureMaterialChildren(material: Element) {
            if (material.getAttribute("tokenName") != "clock_classic_material") {
                material.setAttribute("tokenName", "clock_classic_material")
                changed = true
            }
            if (material.getAttribute("version") != "30") {
                material.setAttribute("version", "30")
                changed = true
            }
            disableSecondaryEffects(material)
            val blurCfg = directChildren(material, "BackgroundBlurConfig").firstOrNull()
                ?: document.createElementNS(material.namespaceURI, "BackgroundBlurConfig").also {
                    material.appendChild(it)
                }
            blurCfg.setAttribute("blurBgMode", "0")
            blurCfg.setAttribute("blurContentMode", "1")
            blurCfg.setAttribute("blurRadius", "120")
            blurCfg.setAttribute("blurType", "0")
            blurCfg.setAttribute("disableBlur", "0")
            blurCfg.setAttribute("passWindow", "true")
            blurCfg.setAttribute("rustPassWindow", "true")
            blurCfg.setAttribute("reuseContainer", "true")
            material.appendChild(document.createElementNS(material.namespaceURI, "GlassConfig").apply {
                setAttribute("disableGlass", "0")
                setAttribute("smallBlurRadius", "#ld_glass_small_blur")
                setAttribute("bigBlurRadius", "#ld_glass_big_blur")
                setAttribute("params", CLOCK_GLASS_PARAMS_REFS)
            })
        }

        val material = allMaterials.firstOrNull()
        if (material != null) {
            ensureMaterialChildren(material)
            allMaterials.drop(1).forEach(::disableSecondaryEffects)
            val parentLayer = material.parentNode as? Element
            if (parentLayer != null &&
                root.getAttribute("specialShapeWidget") != "1" &&
                directChildren(parentLayer, "ViewOutlineProvider").isEmpty()
            ) {
                parentLayer.appendChild(document.createElementNS(root.namespaceURI, "ViewOutlineProvider").apply {
                    setAttribute("type", "rect")
                    setAttribute("left", "0")
                    setAttribute("top", "0")
                    setAttribute("right", "#view_width")
                    setAttribute("bottom", "#view_height")
                    setAttribute("radius", "ifelse(#widget_radius,(#widget_radius / #__scale_factor),60)")
                })
            }
            return true
        }

        val layer = document.createElementNS(root.namespaceURI, "Layer").apply {
            setAttribute("frameRate", "-1")
            setAttribute("w", "#view_width")
            setAttribute("h", "#view_height")
            setAttribute("layerType", "bottom")
        }
        val token = document.createElementNS(root.namespaceURI, "MaterialToken").apply {
            setAttribute("tokenName", "clock_classic_material")
            setAttribute("version", "30")
        }
        ensureMaterialChildren(token)
        layer.appendChild(token)
        layer.appendChild(document.createElementNS(root.namespaceURI, "ViewOutlineProvider").apply {
            setAttribute("type", "rect")
            setAttribute("left", "0")
            setAttribute("top", "0")
            setAttribute("right", "#view_width")
            setAttribute("bottom", "#view_height")
            setAttribute("radius", "60")
        })
        val moved = ArrayList<Node>()
        val children = root.childNodes
        for (i in 0 until children.length) {
            val child = children.item(i)
            if (child.nodeType == Node.ELEMENT_NODE && isRenderedTag(elementTag(child as Element))) moved += child
        }
        val first = moved.firstOrNull()
        if (first == null) root.appendChild(layer) else root.insertBefore(layer, first)
        moved.forEach { child -> layer.appendChild(child) }
        return true
    }

    private fun findElements(root: Element, tag: String): List<Element> {
        val found = ArrayList<Element>()
        fun visit(parent: Element) {
            if (elementTag(parent) == tag) found += parent
            val children = parent.childNodes
            for (i in 0 until children.length) {
                val node = children.item(i)
                if (node.nodeType == Node.ELEMENT_NODE) visit(node as Element)
            }
        }
        visit(root)
        return found
    }

    private fun directChildren(parent: Element, tag: String): List<Element> {
        val result = ArrayList<Element>()
        val children = parent.childNodes
        for (i in 0 until children.length) {
            val node = children.item(i)
            if (node.nodeType == Node.ELEMENT_NODE && elementTag(node as Element) == tag) result += node
        }
        return result
    }

    private fun elementTag(element: Element): String =
        element.localName ?: element.tagName.substringAfter(':')

    private fun classify(tag: String): String = when (tag) {
        "Image", "ImageNumber" -> "image"
        "Text", "Time", "DateTime", "BitmapText" -> "text"
        "Rectangle", "Circle", "Arc", "Line" -> "background"
        "Group", "Layer", "List", "LinearLayout", "FrameLayout", "Array" -> "container"
        "Button", "Slider", "CheckBox", "RadioButton" -> "interactive"
        else -> "other"
    }

    private fun isSafeField(value: String): Boolean =
        value.length <= 256 && value.none { it == '\t' || it == '\n' || it == '\r' }

    private fun InputStream.readBounded(maxBytes: Int): ByteArray {
        val out = ByteArrayOutputStream()
        val buffer = ByteArray(16 * 1024)
        var total = 0
        while (true) {
            val n = read(buffer)
            if (n < 0) break
            total += n
            require(total <= maxBytes) { "XML exceeds size limit" }
            out.write(buffer, 0, n)
        }
        return out.toByteArray()
    }

    private fun InputStream.copyBoundedTo(output: OutputStream, maxBytes: Long): Long {
        val buffer = ByteArray(32 * 1024)
        var total = 0L
        while (true) {
            val n = read(buffer)
            if (n < 0) break
            total += n
            require(total <= maxBytes) { "ZIP entry exceeds size limit" }
            output.write(buffer, 0, n)
        }
        return total
    }

    private fun crc32(bytes: ByteArray): Long {
        val crc = java.util.zip.CRC32()
        crc.update(bytes)
        return crc.value
    }

    data class FileLike(val file: java.io.File) {
        val length: Long get() = file.length()
    }
}
