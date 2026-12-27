package com.hellovoid.liquiddock

import org.junit.Assert.assertEquals
import org.junit.Test

class PrismalSamplingEngineSupportTest {
    private fun status(code: String?) = buildMap {
        put("pid", "123")
        code?.let { put("prismal_sampling_capability", it) }
    }

    @Test fun distinguishesObservedCapabilityFromInstallFailure() {
        assertEquals(PrismalSamplingEngineSupport.NOT_CHECKED, prismalSamplingEngineSupportFromStatus(status(null), 123, 100, 0))
        assertEquals(PrismalSamplingEngineSupport.NOT_CHECKED, prismalSamplingEngineSupportFromStatus(status("0"), 123, 100, 0))
        assertEquals(PrismalSamplingEngineSupport.UNSUPPORTED, prismalSamplingEngineSupportFromStatus(status("1"), 123, 100, 0))
        assertEquals(PrismalSamplingEngineSupport.MATCHED_NOT_READY, prismalSamplingEngineSupportFromStatus(status("2"), 123, 100, 0))
        assertEquals(PrismalSamplingEngineSupport.SUPPORTED, prismalSamplingEngineSupportFromStatus(status("3"), 123, 100, 0))
        assertEquals(PrismalSamplingEngineSupport.PHONE_COMPOSE_ONLY, prismalSamplingEngineSupportFromStatus(status("4"), 123, 100, 0))
        assertEquals(PrismalSamplingEngineSupport.PHONE_MOTION, prismalSamplingEngineSupportFromStatus(status("5"), 123, 100, 0))
    }

    @Test fun ignoresStaleOrMalformedSnapshots() {
        assertEquals(PrismalSamplingEngineSupport.NOT_CHECKED, prismalSamplingEngineSupportFromStatus(status("1"), 456, 100, 0))
        assertEquals(PrismalSamplingEngineSupport.NOT_CHECKED, prismalSamplingEngineSupportFromStatus(status("3"), 123, 100, 101))
        assertEquals(PrismalSamplingEngineSupport.NOT_CHECKED, prismalSamplingEngineSupportFromStatus(status("garbage"), 123, 100, 0))
        assertEquals(PrismalSamplingEngineSupport.NOT_CHECKED, prismalSamplingEngineSupportFromStatus(emptyMap(), null, 100, 0))
    }
}
