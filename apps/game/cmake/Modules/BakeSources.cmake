# One sha256 of the sources a bake is made with (src/CMakeLists.txt: content, motion), each by its path from ROOT
# and its bytes, so the same sources say the same in any checkout. staging and terra prepare key what they keep by it.

file(READ "${SRCS_FILE}" SRCS)
set(ALL "")
foreach(P ${SRCS})
	file(SHA256 "${P}" H)
	file(RELATIVE_PATH R "${ROOT}" "${P}")
	string(APPEND ALL "${R} ${H}\n")
endforeach()
string(SHA256 DIGEST "${ALL}")
file(WRITE "${OUTPUT}" "${DIGEST}\n")
