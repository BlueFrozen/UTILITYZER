ardour {
	["type"]    = "dsp",
	name        = "UTILITYZER test signal",
	category    = "Utility",
	license     = "GPLv3",
	author      = "AudioColor",
	description = [[A tone and a click every quarter of a second, counted from the start of the song]]
}

function dsp_ioconfig ()
	return { { audio_in = -1, audio_out = -1 } }
end

function dsp_params ()
	return { { ["type"] = "input", name = "Level", min = 0, max = 1, default = 1 } }
end

local rate = 48000
function dsp_init (r) rate = r end

function dsp_run (ins, outs, n)
	local level = CtrlPorts:array ()[1]
	local rolling = Session:transport_rolling ()
	local from = Session:transport_sample ()
	for c = 1, #outs do
		local out = {}
		local w = 2 * math.pi * (c == 1 and 500 or 375) / rate
		for i = 1, n do
			local at = from + i - 1
			local v = 0
			if rolling and at >= 0 then
				v = 0.125 * math.sin (w * (at % (8 * rate)))
				local k = at % (rate // 4)
				-- (a burst around 6 kHz, 2 ms long)
				if k < 96 then v = v + 0.5 * (1 - k / 96) * math.cos (2 * math.pi * k / 8) end
			end
			out[i] = level * v
		end
		outs[c]:set_table (out, n)
	end
end
