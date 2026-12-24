-- <DAW>-lua scene.lua <folder> <mode> [parameter=value ...]: UTILITYZER on track A of a recorded session.
--   dry       without the plug-in
--   alone     track A only
--   null      track B, the same recording, plays upside down against it
--   switch    track A only, and PITCH is switched on and off while the song plays
--   automate:<parameter>:<value>:<value from 2 s to 4 s>    track A only
local dir, mode = arg[1], arg[2]
load_session (dir, "s")
assert (Session, "no session")
local none = PBD.GroupControlDisposition.NoGroup
local a, b = Session:route_by_name ("A"), Session:route_by_name ("B")
if mode == "null" then
	b:phase_control ():set_phase_invert (0, true)
	b:phase_control ():set_phase_invert (1, true)
else
	b:mute_control ():set_value (1, none)
end

if mode ~= "dry" then
	local id = "ABCDEF019182FAEB41636C724163616E" -- (the same in every version: sessions hang on it)
	local u = ARDOUR.LuaAPI.new_plugin (Session, id, ARDOUR.PluginType.VST3, "")
	assert (not u:isnil (), "UTILITYZER not found")
	assert (a:add_processor_by_index (u, 0, nil, true) == 0, "UTILITYZER not inserted")
	local plugin = u:to_insert ():plugin (0)
	local count = plugin:parameter_count ()
	local index = {}
	for i = 0, count - 1 do index[plugin:parameter_label (i)] = i end
	-- Ardour hides what can't be automated: PITCH's switch, between its knobs and its algorithm
	index["Pitch On"] = index["Pitch Cents"] + 1
	local function set (name, value)
		assert (index[name], "no parameter " .. name)
		assert (ARDOUR.LuaAPI.set_processor_param (u, index[name], value), "not set: " .. name)
	end
	for k = 3, #arg do
		local name, value = string.match (arg[k], "^(.+)=(.+)$")
		set (name, tonumber (value))
	end
	sleep (1)

	local name, low, high = string.match (mode, "^automate:(.+):(.+):(.+)$")
	if name then
		local list, points = ARDOUR.LuaAPI.plugin_automation (u, index[name])
		assert (not list:isnil ())
		for _, p in ipairs { { 0, low }, { 96000, high }, { 192000, low } } do
			points:add (Temporal.timepos_t (p[1]), tonumber (p[2]), false, true)
		end
		points:set_interpolation (Evoral.InterpolationStyle.Discrete)
		local what = Evoral.Parameter (ARDOUR.AutomationType.PluginAutomation, 0, index[name])
		u:to_automatable ():automation_control (what, false):set_automation_state (ARDOUR.AutoState.Play)
	end

	if mode == "switch" then
		set ("Pitch", 0.625)
		Session:goto_start ()
		sleep (1)
		Session:request_roll (ARDOUR.TransportRequestSource.TRS_UI)
		local seen = {}
		for k = 1, 6 do
			set ("Pitch On", k % 2)
			sleep (1)
			seen[k] = u:to_insert ():signal_latency ()
		end
		Session:request_stop (false, false, ARDOUR.TransportRequestSource.TRS_UI)
		sleep (1)
		print ("latency while PITCH goes on and off: " .. table.concat (seen, " "))
		for k = 1, 6 do assert (seen[k] == (k % 2 == 1 and 5760 or 0), "the DAW doesn't know the latency") end
	end
	print ("latency: " .. u:to_insert ():signal_latency () .. ", parameters: " .. count)
end
sleep (1)
Session:save_state ("")
print ("saved")
close_session ()
quit ()
