package com.pedrocamargo.waveod.core.protocol

/** waveod's editor protocol (studio/waveod_studio/protocol.py, src/editor/wv_msgs.c). */
object Commands {
    const val FLASH = 0x1F000000
    const val INFO = 0x1F000001
    const val LIST = 0x1F000002
    const val GET = 0x1F000003
    const val PUT = 0x1F000004
    const val LOAD = 0x1F000005
    const val MOVE = 0x1F000006
    const val COPY = 0x1F000007
    const val DESCRIBE = 0x1F000008
    const val GLOBAL = 0x1F000009
    const val GLOBAL_PUT = 0x1F00000A
    const val LATENCY = 0x1F00000B
    const val LATENCY_GET = 0x1F00000C
    const val LIB_INFO = 0x1F00000D
    const val LIB_WRITE = 0x1F00000E
    const val LIB_COMMIT = 0x1F00000F
    const val CLONES = 0x1F000010
    const val DRUMS = 0x1F000011
    const val DRUM_GET = 0x1F000012
    const val DRUM_PUT = 0x1F000013
    const val DRUM_PLAY = 0x1F000014
    const val RIG = 0x1F000015
    const val BLOCK = 0x1F000016
    const val CATALOG = 0x1F000017
    const val EDIT = 0x1F000018
    const val SETTINGS = 0x1F000019
    const val SETTINGS_PUT = 0x1F00001A
    const val FLASH_STATUS = 0x1F00001E
    const val LOCK_TEST = 0x1F00001F
    const val CONTROLS = 0x1F000020
    const val SCREEN = 0x1F000021
    const val FAVORITES = 0x1F000022
    const val FAV_GET = 0x1F000023
    const val FAV_PUT = 0x1F000024
    const val FAV_OF = 0x1F000025
    const val FAV_APPLY = 0x1F000026
    const val BENCH_ELF = 0x1F00001B
    const val BENCH = 0x1F00001C
    const val PROFILE = 0x1F00001D

    const val EDIT_PARAM = 0
    const val EDIT_ON = 1
    const val EDIT_PLACE = 2
    const val EDIT_MOVE = 3
    const val EDIT_REMOVE = 4
    const val EDIT_REPLACE = 5
    const val EDIT_ROUTE = 6
    const val EDIT_JOINT = 7
    const val EDIT_SCENE = 8
    const val EDIT_VOLUME = 9
    const val EDIT_BPM = 10
    const val EDIT_SAVE = 11
    const val EDIT_SCENE_PICK = 12
    const val EDIT_SCENE_COPY = 13
    const val EDIT_SCENE_REVERT = 14
    const val EDIT_SCENE_NAME = 15
    const val EDIT_SCENE_PARAM = 16
    const val EDIT_NAME = 17
    const val EDIT_INSERT = 18
    const val EDITED = 0xFFFF

    const val NEEDS = 8
}
