import sys
p = sys.argv[1]
s = open(p).read()
if 'CD32X_DIAG' in s:
    print("already patched"); sys.exit(0)
def rep(old, new):
    global s
    if s.count(old) != 1:
        sys.exit("*** main.cpp: expected text not found once: " + old[:60])
    s = s.replace(old, new)

# 1. status codes: shown by the Sub-CPU as STATE:xxxx (green text), like the loader's 4Dxx
rep('static void cdLoadFailed()',
'''/* OL-2 DIAG: 1 = keep the Genesis text on and show status codes (STATE:4Exx / 4Fxx) */
#define CD32X_DIAG 1
#define DIAG(code)  do { if (CD32X_DIAG) CT16(REG_COMM12) = (uint16)(code); } while (0)

static void cdLoadFailed()''')

# 2. osLoadLevel steps
rep('''    /* 1. park the slave in SDRAM */
    while (MARS_SYS_COMM4 != 0);                   /* slave idle */''',
'''    DIAG(0x4F00 | id);                             /* 4Fxx: loading level xx */
    /* 1. park the slave in SDRAM */
    while (MARS_SYS_COMM4 != 0);                   /* slave idle */
    DIAG(0x4E11);                                  /* slave idle */''')
rep('''    while (PARK_STATE != 1);

    /* 2. load from SDRAM, interrupts off */''',
'''    while (PARK_STATE != 1);
    DIAG(0x4E12);                                  /* slave parked */

    /* 2. load from SDRAM, interrupts off */''')
rep('''    /* 3. release the slave */
    PARK_STATE = 2;''',
'''    DIAG(res < 0 ? 0x4EE0 + (-res) : 0x4E13);      /* load done (4EE1 not on disc, 4EE2 bad) */
    /* 3. release the slave */
    PARK_STATE = 2;''')
rep('''    if (res < 0)
        cdLoadFailed();''',
'''    DIAG(0x4E14);                                  /* slave released */
    if (res < 0)
        cdLoadFailed();''')

# 3. keep the Genesis text on in the diag build
rep('''    MARS_SYS_COMM2 = 0;
    cdCmd(CD_CMD_TEXT_ONOFF);''',
'''    MARS_SYS_COMM2 = CD32X_DIAG ? 1 : 0;            /* DIAG: keep the green text visible */
    cdCmd(CD_CMD_TEXT_ONOFF);
    DIAG(0x4E01);                                  /* game code started, before gameInit */''')

# 4. main loop reached
rep('''        updateInput();

        gameUpdate(delta);''',
'''        updateInput();
#ifdef CD32X
        DIAG(0x4E0F);                              /* main loop running */
#endif

        gameUpdate(delta);''')
open(p, 'w').write(s)
print("diag patch applied")
