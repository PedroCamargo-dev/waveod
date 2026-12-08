package com.pedrocamargo.waveod.ui

import com.pedrocamargo.waveod.core.protocol.Chain
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

/** the Studio's measurements fixed: 6 columns on a 120 pitch, blocks of 84, split/merge where the route says */
class ChainStageTest {
    @Test fun serial_is_row_after_row() {
        val e = ChainStage.plainEnds(Chain.SERIAL, 1, 4)
        assertEquals(2, e.size)
        assertEquals(ChainStage.SRC_IN, e[0].src)
        assertEquals(ChainStage.DST_NEXT, e[0].dst)
        assertEquals(ChainStage.SRC_PREV, e[1].src)
        assertEquals(ChainStage.DST_OUT, e[1].dst)
    }

    @Test fun parallel_splits_at_the_first_lane_column_and_merges_where_the_route_says() {
        val s = ChainStage.stage(Chain.PARALLEL, 1, 4, fold = false)
        val split = s.joints.first { it.which == ChainStage.JointMark.SPLIT }
        val merge = s.joints.first { it.which == ChainStage.JointMark.MERGE }
        assertEquals(1, split.col)
        assertEquals(ChainStage.X0 + ChainStage.PITCH, split.x, 0.01f)
        assertEquals(ChainStage.YS[0], split.y, 0.01f)
        assertEquals(4, merge.col)
        assertEquals(ChainStage.X0 + 4 * ChainStage.PITCH, merge.x, 0.01f)
    }

    @Test fun dual_l_r_has_no_merge_and_pans_the_two_outputs() {
        val s = ChainStage.stage(Chain.DUAL, 0, 6, fold = false)
        assertTrue(s.joints.none { it.which == ChainStage.JointMark.MERGE })
        val out = s.marks.filter { it.out }
        assertEquals(2, out.size)
        assertEquals(0, out[0].pan)
        assertEquals(100, out[1].pan)
    }

    @Test fun an_empty_row_two_folds_serial_into_one_line() {
        val s = ChainStage.stage(Chain.SERIAL, 1, 4, fold = true)
        assertEquals(1, s.paths.size)
        val out = s.marks.first { it.out }
        assertEquals(ChainStage.OUT_X, out.x, 0.01f)
        assertEquals(ChainStage.YS[0], out.y, 0.01f)
        assertTrue(s.marks.any { !it.pill && it.loose })
    }

    @Test fun serial_with_blocks_in_row_two_draws_the_uturn() {
        val s = ChainStage.stage(Chain.SERIAL, 1, 4, fold = false)
        assertEquals(2, s.paths.size)
        assertTrue(s.paths[0].contains("V185"))                // the bus between the rows (199 - R)
        assertTrue(s.marks.any { it.row == 1 && !it.out && !it.pill })
        assertTrue(s.marks.any { it.row == 1 && it.out && it.pill })
    }

    @Test fun the_block_centres_are_the_studios() {
        assertEquals(172f, ChainStage.cx(0), 0.01f)
        assertEquals(772f, ChainStage.cx(5), 0.01f)
        assertEquals(98f, ChainStage.cy(0), 0.01f)
        assertEquals(300f, ChainStage.cy(6), 0.01f)
        assertEquals(886f, ChainStage.OUT_X, 0.01f)
        assertEquals(936f, ChainStage.W, 0.01f)
        assertEquals(388f, ChainStage.H, 0.01f)
    }

    @Test fun three_rows_stand_closer_like_the_studio() {
        assertEquals(18, ChainStage.cells(3))
        assertEquals(262f, ChainStage.cy(6, 3), 0.01f)
        assertEquals(426f, ChainStage.cy(12, 3), 0.01f)
        assertEquals(514f, ChainStage.height(3), 0.01f)
    }

    @Test fun the_third_row_is_drawn_with_its_own_diamonds() {
        val ends = listOf(
            ChainStage.RowEnd(ChainStage.SRC_IN, ChainStage.DST_NEXT),
            ChainStage.RowEnd(ChainStage.SRC_PREV, ChainStage.DST_OUT),
            ChainStage.RowEnd(ChainStage.SRC_SPLIT, ChainStage.DST_MERGE, scol = 0, drow = 1, dcol = 6),
        )
        val s = ChainStage.stage(ends, fold = false)
        assertEquals(514f, s.h, 0.01f)
        val split = s.joints.first { it.which == ChainStage.JointMark.SPLIT3 }
        val merge = s.joints.first { it.which == ChainStage.JointMark.MERGE3 }
        assertEquals(0, split.col)
        assertEquals(ChainStage.YS3[0], split.y, 0.01f)
        assertEquals(6, merge.col)
        assertEquals(1, merge.row)
        assertEquals(ChainStage.YS3[1], merge.y, 0.01f)
    }
}
