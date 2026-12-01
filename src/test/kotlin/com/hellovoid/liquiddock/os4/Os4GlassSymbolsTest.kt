package com.hellovoid.liquiddock.os4

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test
import org.tukaani.xz.LZMA2Options
import org.tukaani.xz.XZOutputStream
import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder

class Os4GlassSymbolsTest {
    private val target = "0x9000:88,0x9400:140,0x9800:88"
    private val names = listOf(
        "BlurUtilities.isGlassMaterialSupported",
        "BlurUtilities.isHyperMaterialSupported",
        "BlurUtilities.isMaterialDisabled",
    )
    private val folderSizeNames = listOf(
        "BigFolderCommonStrategy.calItemSize",
        "GridController.getMiuiWidgetSizeSpec",
        "FolderIconWidget._buildTitle",
    )
    private val widgetScaleNames = listOf(
        "MiuiWidgetContainer._wrapPadHostViewWithFullSizeScale",
        "MiuiWidgetContainer._buildPhoneWidgetContainer",
        "MiuiWidgetContainer._buildPadWidgetContainer",
        "MamlWidgetContainer._mamlWidget",
        "WidgetContainerWidget.wrapWithStackBackground",
        "MiuiWidgetManager.getDefaultOptionsForWidget",
        "MamlWidgetGetxController.getResizeScale",
        "MamlWidgetGetxController.pushUpdateScale",
        "WidgetContainerWidget.widgetContainerWidth",
        "WidgetContainerWidget.widgetContainerHeight",
        "WidgetContainerWidget.widgetTopPadding",
        "GridController.miuiWidgetPaddingTop",
        "WidgetContainerWidget.padSplitScaleContainer",
    )

    private fun buffer(bytes: ByteArray) = ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN)

    private fun header(bytes: ByteArray, sections: Int, shstr: Int): ByteBuffer {
        val b=buffer(bytes)
        b.put(0,0x7f); b.put(1,'E'.code.toByte()); b.put(2,'L'.code.toByte())
        b.put(3,'F'.code.toByte()); b.put(4,2); b.put(5,1)
        b.putLong(40,128); b.putShort(58,64); b.putShort(60,sections.toShort())
        b.putShort(62,shstr.toShort())
        return b
    }
    private fun section(b: ByteBuffer, i: Int, name: Int, type: Int,
                        offset: Long, size: Long, link: Int=0, entry: Long=0) {
        val p=128+i*64
        b.putInt(p,name); b.putInt(p+4,type)
        b.putLong(p+24,offset); b.putLong(p+32,size)
        b.putInt(p+40,link); b.putLong(p+56,entry)
    }

    private fun miniElf(): ByteArray {
        val out=ByteArray(4096)
        val b=header(out,4,3)
        val shnames="\u0000.symtab\u0000.strtab\u0000.shstrtab\u0000".toByteArray()
        shnames.copyInto(out,3072)
        val stringTable=ByteArrayOutputStream().apply { write(0) }
        val allNames = names + folderSizeNames + widgetScaleNames
        val offsets=allNames.map { n ->
            val at=stringTable.size()
            stringTable.write(n.toByteArray())
            stringTable.write(0)
            at
        }
        val strings=stringTable.toByteArray()
        strings.copyInto(out,1536)
        section(b,1,1,2,512,(allNames.size + 1L)*24L,2,24)
        section(b,2,9,3,1536,strings.size.toLong())
        section(b,3,17,3,3072,shnames.size.toLong())
        for(i in 1..allNames.size) {
            val base=512+i*24
            b.putInt(base,offsets[i-1]); b.put(base+4,2)
            b.putShort(base+6,1)
            b.putLong(base+8,if(i <= 3) 0x9000L+(i-1)*0x400 else 0x9800L+(i-4)*0x400)
            b.putLong(base+16,if(i==2)140 else if(i<=3)88 else 128)
        }
        return out
    }

    private fun vendorElf(mini: ByteArray): ByteArray {
        val compressed=ByteArrayOutputStream()
        XZOutputStream(compressed,LZMA2Options()).use { it.write(mini) }
        val packed=compressed.toByteArray()
        val outer=ByteArray(1024+packed.size)
        val b=header(outer,3,2)
        val strings="\u0000.gnu_debugdata\u0000.shstrtab\u0000".toByteArray()
        strings.copyInto(outer,768)
        packed.copyInto(outer,1024)
        section(b,1,1,1,1024,packed.size.toLong())
        section(b,2,16,3,768,strings.size.toLong())
        return outer
    }

    @Test fun resolvesThreeDartAotFunctionsFromMiniElf() {
        assertEquals(target,Os4GlassSymbols.fromMiniElf(miniElf()))
    }

    @Test fun resolvesFolderSizingTargets() {
        assertEquals(
            "0x9800:128,0x9c00:128,0xa000:128",
            Os4GlassSymbols.extractResolved(vendorElf(miniElf()))?.folderSizeTargets,
        )
    }

    @Test fun resolvesXzCompressedGnuDebugdata() {
        assertEquals(target,Os4GlassSymbols.extract(vendorElf(miniElf())))
    }

    @Test fun rejectsAmbiguousAndMissingSymbols() {
        val duplicate=miniElf()
        val b=buffer(duplicate)
        duplicate.copyInto(duplicate,512+4*24,512+24,512+48)
        b.putLong(512+4*24+8,0xb000)
        b.putLong(128+64+32,5L*24L)
        assertNull(Os4GlassSymbols.fromMiniElf(duplicate))
        val missing=miniElf()
        buffer(missing).putInt(512+3*24,0)
        assertNull(Os4GlassSymbols.fromMiniElf(missing))
    }

    @Test fun resolvesIndependentTargetsWithoutGlassGateSymbols() {
        val mini = miniElf()
        buffer(mini).putInt(512 + 3 * 24, 0)
        val targets = Os4GlassSymbols.extractResolved(vendorElf(mini))
        assertEquals("", targets?.glass)
        assertEquals("0x9800:128,0x9c00:128,0xa000:128", targets?.folderSizeTargets)
        val expectedWidgetScale = (0 until 13).joinToString(",") { i ->
            "0x" + (0x9800L + (i + 3) * 0x400L).toString(16) + ":128"
        }
        assertEquals(expectedWidgetScale, targets?.widgetScaleTargets)
    }
}
