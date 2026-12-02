	.assume	adl=1
	.section	.rodata

	.global	_payload
	.global	_payload_end
_payload:
	.db	"APPINST", 1
	.d24	_payload_end - .L.data
.L.data:
	.incbin	"app.zx7"
_payload_end:
