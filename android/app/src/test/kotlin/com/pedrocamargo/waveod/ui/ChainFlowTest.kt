package com.pedrocamargo.waveod.ui

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class ChainFlowTest {
    @Test fun layout_on_the_tablet_is_four_columns() {
        val l = ChainFlow.layout(407f)
        assertEquals(4, l.cols)
        assertEquals(68.75f, l.tile, 0.01f)
        assertEquals(40f, l.side, 0.01f)
    }

    @Test fun layout_on_360_is_three_columns() {
        val l = ChainFlow.layout(360f)
        assertEquals(3, l.cols)
        assertEquals(78.67f, l.tile, 0.05f)
        assertEquals(40f, l.side, 0.01f)
    }

    @Test fun layout_on_904_caps_the_tile_and_centres() {
        val l = ChainFlow.layout(904f)
        assertEquals(6, l.cols)
        assertEquals(92f, l.tile, 0.01f)
        assertEquals(142f, l.side, 0.01f)
    }

    @Test fun fit_tile_shrinks_to_the_available_height() {
        assertEquals(64.5f, ChainFlow.fitTile(68.75f, 452f, 4, 194f), 0.01f)
        assertEquals(68.75f, ChainFlow.fitTile(68.75f, 600f, 3, 110f), 0.01f)
        assertEquals(ChainFlow.MIN_FIT_TILE, ChainFlow.fitTile(68.75f, 300f, 4, 194f), 0.01f)
    }

    @Test fun serial_is_one_segment_of_twelve() {
        val s = ChainFlow.segments(0, 0, 6, null, (0..9).toSet())
        assertEquals(1, s.size)
        assertEquals((0..11).toList(), s[0].cells)
        assertNull(s[0].label)
    }

    @Test fun parallel_keeps_a_and_b_and_drops_empty_pre_post() {
        val s = ChainFlow.segments(1, 0, 6, null, (0..9).toSet())
        assertEquals(listOf("CAMINHO A", "CAMINHO B · EM PARALELO"), s.map { it.label })
        assertEquals((0..5).toList(), s[0].cells)
        assertEquals(0, s[0].splitAt); assertEquals(6, s[0].mergeAt)
        assertEquals((6..11).toList(), s[1].cells)
    }

    @Test fun parallel_keeps_pre_and_post_in_the_top_lane() {
        val s = ChainFlow.segments(1, 2, 5, null, (0..11).toSet())
        assertEquals(listOf("CAMINHO A", "CAMINHO B · EM PARALELO"), s.map { it.label })
        assertEquals((0..5).toList(), s[0].cells)
        assertEquals(2, s[0].splitAt)     // the diamond after cells 0,1 (Pré)
        assertEquals(5, s[0].mergeAt)     // the diamond before cell 5 (Pós)
        assertEquals((6..11).toList(), s[1].cells)
    }

    @Test fun a_short_lanes_list_still_shows_both_bands() {
        val s = ChainFlow.segments(1, 0, 6, listOf(1, 1, 1, 1, 1, 1), (0..10).toSet())
        assertEquals(listOf("CAMINHO A", "CAMINHO B · EM PARALELO"), s.map { it.label })
        assertEquals((0..5).toList(), s[0].cells)
        assertEquals((6..11).toList(), s[1].cells)
    }

    @Test fun lanes_that_hide_the_second_lane_fall_back_to_the_mode() {
        val s = ChainFlow.segments(2, 0, 6, List(12) { 0 }, (0..10).toSet())
        assertEquals(listOf("CAMINHO L", "CAMINHO R"), s.map { it.label })
        assertEquals((6..11).toList(), s[1].cells)
    }

    @Test fun dual_labels_l_and_r() {
        val s = ChainFlow.segments(2, 0, 6, null, (0..9).toSet())
        assertEquals(listOf("CAMINHO L", "CAMINHO R"), s.map { it.label })
        assertNull(s[0].mergeAt)
    }
}
