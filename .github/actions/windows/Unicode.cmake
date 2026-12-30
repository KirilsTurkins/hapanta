# Match library/packages/text/unicode/ucd.hap. A missing input would
# otherwise drop a conformance suite from CTest at configure time.
cmake_minimum_required(VERSION 3.24)
if(NOT DEST)
    message(FATAL_ERROR "Pass -DDEST=<Unicode test directory>")
endif()

function(ucd path digest)
    file(DOWNLOAD "https://www.unicode.org/Public/18.0.0/ucd/${path}"
        "${DEST}/${path}" EXPECTED_HASH "SHA256=${digest}" TLS_VERIFY ON TIMEOUT 120)
endfunction()

ucd(BidiCharacterTest.txt 045b24d2c8ab066951bd32fe8c6b4de34647f72b5b1c7df0265f24ab53573e01)
ucd(CaseFolding.txt a004797658a457bec4dc11683e39f69249ea3b595b752dbea6721c4c9f587b0d)
ucd(NormalizationTest.txt 25a50d816764b04abfb4a646d3eb2b2a803284c3873d9a06757b94fe4513dde3)
ucd(SpecialCasing.txt 8538dea57c184f1ef3783885ea79677b10f6efa06423717157e63712f14d1ad2)
ucd(auxiliary/GraphemeBreakTest.txt b0cf047ee94485bbdc846de2b902f5f8a815f6b674f9d04223cddadd91c9df31)
ucd(auxiliary/SentenceBreakTest.txt 84ca7516e7bd1203ab7e8d888ae77f0a0af0a254d10e09a2847000588848885c)
ucd(auxiliary/WordBreakTest.txt 3dd70c071781276067c680d87303f60434adce7b067bd063194af374edad86a5)
