-- <DAW>-lua record.lua <folder>: a new session with the test signal recorded on track "A" and the same recording
-- on track "B" (recorded on both, they would begin a block apart now and then)
create_session (arg[1], "s", 48000)
local none = PBD.GroupControlDisposition.NoGroup
local source = Session:new_audio_route (2, 2, nil, 1, "Source", ARDOUR.PresentationInfo.Flag.AudioBus, ARDOUR.PresentationInfo.max_order):front ()
local signal = ARDOUR.LuaAPI.new_luaproc (Session, "UTILITYZER test signal")
assert (not signal:isnil (), "no test signal")
source:add_processor_by_index (signal, 0, nil, true)
signal:activate ()
source:output ():disconnect_all (nil)
local function track (name)
	local t = Session:new_audio_track (2, 2, nil, 1, name, ARDOUR.PresentationInfo.max_order, ARDOUR.TrackMode.Normal, true):front ()
	t:input ():disconnect_all (nil)
	return t
end
local a, b = track ("A"), track ("B")
for c = 0, 1 do
	assert (a:input ():audio (c):connect (source:output ():audio (c):name ()) == 0, "not connected")
end
a:rec_enable_control ():set_value (1, none)
sleep (1)
Session:goto_start ()
sleep (1)
Session:maybe_enable_record ()
Session:request_roll (ARDOUR.TransportRequestSource.TRS_UI)
sleep (6)
Session:request_stop (false, false, ARDOUR.TransportRequestSource.TRS_UI)
sleep (2)
Session:disable_record (false, false)
a:rec_enable_control ():set_value (0, none)
local n = 0
for r in a:playlist ():region_list ():iter () do
	n = n + 1
	print ("recorded " .. r:length ():samples () .. " samples from " .. r:position ():samples ())
	b:playlist ():add_region (ARDOUR.RegionFactory.clone_region (r, false, false), r:position (), 1, false)
end
assert (n > 0, "nothing recorded")
Session:remove_route (source)
sleep (1)
Session:save_state ("")
close_session ()
quit ()
