"""fwports' adapter, built by fwports/adapter/gen.py from adapter.c (do not edit): the code, the offsets of its
absolute words (addresses inside the code, relocated against the code region), its entry points and its table."""
CODE = bytes.fromhex(
    '80b501464ff4fa7000220860c1e901020448ca6001220a74026818469047002080bd00bf6800000070b584b04b6940f8'
    '043f044605468a688b7e44f8042f094a05f80c3fcb688360b1f818c05668d1e900e30a696146cde9005070460294b047'
    '04b070bd680000000000000000000000'
)
RELOCS = [36, 100]
INIT = 0x1
PROCESS = 0x29
TABLE = 0x68
STATE_SIZE = 20                 # struct fwp_state
