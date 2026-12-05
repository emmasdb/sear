*---------------------------------------------------------------------*
* Glue code to link from XPLINK C++ to RACF R_usermap (IRRSIM00)      *
*---------------------------------------------------------------------*
         SYSSTATE AMODE64=YES,ARCHLVL=OSREL,OSREL=SYSSTATE

CALSIM   TITLE 'Glue code to call RACF R_usermap'
         EJECT ,

*---------------------------------------------------------------------*
* Establish an XPLINK stack frame in the caller's LE environment     *
*---------------------------------------------------------------------*
CALSIM   CELQPRLG DSASIZE=DSASIZ,     Use calculated size of DSA       *
               BASEREG=NONE,          Use relative addressing          *
               PARMWRDS=3,            This routine needs 3 parms       *
               PARMREG=11,            Location of callers parms        *
               ENTNAME=callIrrsim00,  Special entry point name         *
               PSECT=CALSIM1          Psect name to use

callIrrsim00 ALIAS C'callIrrsim00'
         USING AUTOSTG,R4             Our DSA
         USING MYPARMS,R11            Parameters supplied to us
         EJECT ,

CEEWSA   LOCTR
C_WSA64  CATTR DEFLOAD,RMODE(64),PART(CALSIM1)
         DC    D'0'
CALSIM   LOCTR

*---------------------------------------------------------------------*
* Use save areas 64 bytes after the parameter list.                   *
*---------------------------------------------------------------------*
         LA    R12,64(R1)
         USING STOR31,R12

         LA    R13,SAVEAREA           Point R13 at the save area ...
         XC    SAVEAREA,SAVEAREA      ... and clear
         EJECT ,

*---------------------------------------------------------------------*
* Call IRRSIM00 in the correct AMODE.                                 *
*---------------------------------------------------------------------*
CALLPROG DS    0H
         LARL  R15,=V(IRRSIM00)       Entry point to R_usermap routine
         L     R15,0(0,R15)
         SAM31
         STMH  R2,R14,SAVEHIGH        Save the high halves
         BALR  R14,R15                Off we go ...
         LMH   R2,R14,SAVEHIGH        Restore the high halves
         SAM64
         LR    R3,R15                 Return RC from IRRSIM00
         EJECT ,

*---------------------------------------------------------------------*
* Set return code and terminate                                       *
*---------------------------------------------------------------------*
RETURN   DS    0H
         CELQEPLG ,
         EJECT ,

         DROP  R4
         DROP  R11
         DROP  R12

*---------------------------------------------------------------------*
* Dynamic storage                                                     *
*---------------------------------------------------------------------*
AUTOSTG  DSECT ,
         CEEDSA SECTYPE=XPLINK        Map CEE Dynamic Save Area
*
PARMLIST DS    0D
PARM1    DS    AD
PARM2    DS    AD
PARM3    DS    AD
PARM4    DS    AD
PARM5    DS    AD
PARM6    DS    AD
PARM7    DS    AD
PARM8    DS    AD
*
IRRSRC   DS    FD
*
DSASIZ   EQU   *-PARMLIST+CEEDSAHPSZ  Length of DSA required
         EJECT ,

*---------------------------------------------------------------------*
* Parameter list supplied to us on entry.                             *
*---------------------------------------------------------------------*
MYPARMS  DSECT ,
         DS    0FD
DATAPTR  DS    AD
FUNCID   DS    FD
DSAPTR   DS    AD
         EJECT ,

*---------------------------------------------------------------------*
* Storage we need to specifically acquire in 31-bit                   *
*---------------------------------------------------------------------*
STOR31   DSECT ,
         DS    0F
SAVEAREA DS    18F                    Save area for called routine
SAVEHIGH DS    13F                    R2-R14 high half save area

STOR31L  EQU   *-STOR31
         EJECT ,

*---------------------------------------------------------------------*
* Includes                                                            *
*---------------------------------------------------------------------*
         PUSH  PRINT
         PRINT OFF

         CVT   DSECT=YES              Map CVT
         IRRPCOMP ,                   Parm list & func code mappings
         CEECAA ,                     Map LE Common Anchor Area
         REGDEFS ,                    Register equates

         POP   PRINT
         EJECT ,

*---------------------------------------------------------------------*
* End of program                                                      *
*---------------------------------------------------------------------*
         END   CALSIM