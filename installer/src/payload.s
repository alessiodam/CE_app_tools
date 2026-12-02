	.assume	adl=1
	.section	.rodata

	.global	_payload
	.global	_payload_end
_payload:
	.incbin	"payload.bin"
_payload_end:
