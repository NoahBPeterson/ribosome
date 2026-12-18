## Audio and music

Spore's audio is built on EA's audio engine (namespace EA::Audio, with the SP::Audio layer on top) and an embedded Pure Data style patch runtime called EAPD. Game code sends messages to an audio thread to start, move and stop sounds, a listener object follows the camera, mix modes pause or duck groups of sounds, ambience layers follow the planet surface, and the game generates city music from notes. A mod could play any existing sound at a position, change volume and mute, veto or log sounds as they start, move or react to the listener, and watch for events that audio patches send back to the game. Ribosome's docs/api.md has no audio or sound functions, so no capability below is marked as already present; the scripts-side names are suggestions taken from the first-pass findings, and the review marks where they overstate what the code offers. Most engine calls run on the audio thread, so any Luau callback or call would have to be queued across threads.

Addresses are written Spore, then Galactic Adventures. Status is the match status from the review (exact, equivalent, partial, complete-not-exact). Sources are paths under /Users/noahpeterson/Documents/Projects/spore-decomp.

### Best first

- Audio preference volumes and mute (0x00a411b0, 0x00a412c0, 0x00a41280): static functions on a global list, no object pointer needed; read or duck music, effects and voice volume. Verified in code.
- Play a named sound at a position (Start3dSoundByName, 0x00571f80): plays any existing game sound at a creature, building or cursor; the message layout is confirmed from the receiving function. Verified in code.
- Stop all sounds and mute (0x00a2be10, 0x00a233b0): silence game audio during a mod cutscene or menu; high value, easy. Mute only affects sounds that report property 0x9d554d95.
- Observe or veto sound starts (StartSoundFromCommand 0x00a28120, TryStartSound 0x00a28450): one hook sees every sound; the veto is the return value of the distance and polyphony test. Runs on the audio thread.
- Patch events to the game (message 0x41638ca via sendgame): a script can react to audio-side events such as a beat; the message is shared with other systems, so a listener must filter by payload.
- Listener moved message (0x020c089c, posted by cListener::Update 0x00a3bc70): the exact camera-relative point the sound system uses, with a 3x3 matrix, for free.
- Ambience voice ended (message 0x03a127dc, subtype 0x03a129e8): a clean event, handler matches the source exactly.
- Creature footstep and animation sound hooks (nSPCreatureAnim::PlayFootstep 0x009a6a00, PlaySound 0x009a5090): add or change a sound per step; verified in code but not tried in game.
- Distance gain formula (0x00a1afb0): small, hookable, the formula is read exactly; lets a mod flatten or steepen falloff.

### Playing sounds and sound events

Sounds are started by a message sent from the game thread to the audio thread. Start3dSoundByName builds that message, and most game code (creature animation, the editors, patches) goes through it. Hooks on the start path see every sound the game starts. Calls into the audio engine itself run on the audio thread, so Ribosome would need to queue them or use the message path.

**Play a named sound at a world position (sound-start message)**

- What the game does: Primitive behind most sound starts: an audio-system message 0x3475365 carrying a sound key (hash, key 0x3475381) or name string (0x347537e), an object/voice id (0x3475385) and x, y, z floats (0x3475391, 0x3475395, 0x3475398). Start3dSoundByName (0x00571f80) builds and sends it; the animation code (nSPCreatureAnim::PlaySound) and the editor use the same message. PatchSoundStart (0x00e82620) hashes a name with FNV-1, gets a fresh sound/voice id from the audio system and either sends that message (position given) or records an event with no position. EapdSystemData::Play reads a sound name from a group parameter's configuration (key 0x4a5b8d2), looks up its handle and calls Start3dSoundByName at the group's position; PlayOrStop with stop releases the group reference and removes it from its table.
- What a mod could do: Play any existing game sound at a creature, building or cursor position from a script; tie a sound to an object by sending a new message as it moves.
- Suggested Luau API: `audio.playAt('sound_name', x, y, z) -> voiceId (native: hash name with FNV-1, call Start3dSoundByName 0x00571f80 with a fresh voice id)`.
- Access: call. Value high, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: Read PatchSoundStart, Start3dSoundByName, EapdSystemData::Play/PlayOrStop and StartSoundFromCommand. Merged the three duplicate 'play named sound at position' findings (PatchSoundStart, EapdSystemData::Play, Start3dSoundByName). The sound-start message layout is confirmed by the receiving function StartSoundFromCommand. Play/PlayOrStop 'stop' only releases the group reference and marks the group; it does not stop a voice by handle. Offsets in cPlaceableSound etc. not used here. Caveats: Read from source only, not tried in game. Sound names/keys must exist in the game's sound resources and the key namespace is not enumerated. The sound id comes from audio-system vtable slot +0x20 (GetSoundId); the call goes to the audio thread through the message queue, so it is safe from the game thread but there is no completion callback. Coordinate space (Y or Z up) not confirmed. Stopping a sound by handle is not part of this path.
- Data: FNV-1 hash of sound name (offset basis 0x811c9dc5); Start3dSoundByName at 0x00571f80; RecordEvent2 at 0x00435ed0.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::PatchSoundStart | 0x00e82620 | 0x00e82620 | exact | src/game/SPGonzago/SPCellSlowCompile.cpp:444 |
| PostSoundMessage wrapper (FUN_00e826e0) | 0x00e826e0 | 0x00e826e0 | exact | src/game/SPGonzago/SPCellSlowCompile.cpp:488 |
| AudioSetListener3 wrapper (FUN_00e82700) | 0x00e82700 | 0x00e82700 | exact | src/game/SPGonzago/SPCellSlowCompile.cpp:495 |
| EapdSystemData::Play | 0x00a449a0 | 0x00a44970 | equivalent | src/game/SPAudio/SPAudioSystem.cpp:1551 |
| EapdSystemData::PlayOrStop | 0x00a44a80 | 0x00a44a50 | exact | src/game/SPAudio/SPAudioSystem.cpp:1598 |
| EapdSystemData::SetListener | 0x00a44230 | 0x00a44200 | exact | src/game/SPAudio/SPAudioSystem.cpp:1659 |
| EapdSystemData::Remove | 0x00a441b0 | 0x00a44180 | exact | src/game/SPAudio/SPAudioSystem.cpp:1642 |
| Start3dSoundByName | 0x00571f80 | 0x00571f80 | exact | src/game/SPGonzago/SPTribeHut.cpp:886 |

**Positioned sound slots**

- What the game does: SoundSlots (the sound system of the city display) play a named sound in a slot, set its position, and stop it. Stopping calls three audio-object methods with fixed ids (0x347536b, 0x3475385, 0x34753a0). Slot 0 is protected from release in ClearAll-style routines.
- What a mod could do: Play a custom sound at a planet or city position, or stop it.
- Suggested Luau API: `game.audio.playAt(name, pos) ; game.audio.stop(handle)`.
- Access: call. Value medium, difficulty easy.
- Trust: Verified in code: the review read the cited function bodies. Review note: Read the SoundSlots functions: slots 1..0x17 are used (slot 0 is skipped), start-by-name calls Start3dSoundByName, set-position calls AudioSetListener3 and stores squared distance to the camera target. Owning class is not named in the source, so "city display" is a guess. Caveats: Class owner of SoundSlots is unnamed; the "city display" attribution is inferred. Slot count 0x17 usable slots. Field offsets from the header not relied on.
- Data: Audio ids 0x347536b, 0x3475385, 0x34753a0; slot distance default FLT_MAX

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SoundSlots play (named sound) | 0x00bc2240 | 0x00bc23b0 | exact | src/game/SPGonzago/_at_00bc0000.cpp:2917 |
| SoundSlots set position | 0x00bc23d0 | 0x00bc2540 | exact | src/game/SPGonzago/_at_00bc0000.cpp:2968 |
| SoundSlots stop all | 0x00bc21c0 | 0x00bc2330 | exact | src/game/SPGonzago/_at_00bc0000.cpp:2892 |
| SoundSlots stop one | 0x00bc2180 | 0x00bc22f0 | exact | src/game/SPGonzago/_at_00bc0000.cpp:2879 |

**Sound start command handler (hook point for all sounds)**

- What the game does: Sounds are started by a command packed into the queue (id, key, and parameters). StartSoundFromCommand looks up an existing sound by id, otherwise reads a key from the command and creates one. NewSound allocates a sound object and places it in the sound table.
- What a mod could do: Observe or veto every sound that starts (react to game sounds, replace a sound key with another).
- Suggested Luau API: `native hook on StartSoundFromCommand (0x00a28120); no Luau API until a safe thread bridge exists`.
- Access: call. Value medium, difficulty hard.
- Trust: Verified in code: the review read the cited function bodies. Review note: Read StartSoundFromCommand. It finds an existing sound by id, else takes key 0x3475381 or hashes the name in 0x347537e, refuses if the key is not in the sound map, optionally reads a position (0x3475391/95/98), calls StartSound, then applies the remaining parameters and gain. A hook here observes every sound start. Merged detail on the message into the play-sound finding; kept as hook-only. Caveats: Read from source only. Runs on the audio worker; the command queue (CmdQueue, 0x00a45780) is the main-thread-to-audio path. Sound key namespace not enumerated. Parameter getters in the decompile use GetBool for the float position reads, so types need checking.
- Data: Command parameter key 0x3475381 (sound key); parameter accessors in AudioCommandQueue.cpp.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::System::StartSoundFromCommand | 0x00a28120 | 0x00a280e0 | equivalent | src/game/SPAudio/AudioSystem.cpp:7550 |
| EA::Audio::System::NewSound | 0x00a20d60 | 0x00a20cd0 | exact | src/game/SPAudio/AudioSystem.cpp:4890 |
| EA::Audio::System::DoCommand | 0x00a2c6c0 | 0x00a2c660 | equivalent | src/game/SPAudio/AudioSystem.cpp:9260 |
| EA::Audio::System::DoCommandMainThread | 0x00a31f20 | 0x00a31ec0 | equivalent | src/game/SPAudio/AudioSystem.cpp:11182 |
| cAudioSystem::DoCommandMainThread | 0x00a45780 | 0x00a45750 | equivalent | src/game/SPAudio/SPAudioSystem.cpp:2153 |
| CmdQueue::AddFloat | 0x00a10060 | 0x00a0ffe0 | exact | src/game/SPAudio/_at_00a10000.cpp:354 |
| CmdQueue::AddUint32 | 0x00a10120 | 0x00a100a0 | exact | src/game/SPAudio/_at_00a10000.cpp:362 |
| CmdQueue::AddVoidPtr | 0x00a101e0 | 0x00a10160 | exact | src/game/SPAudio/_at_00a10000.cpp:370 |
| CmdQueue::Append | 0x00a0fff0 | 0x00a0ff70 | exact | src/game/SPAudio/_at_00a00000.cpp:138 |

**Distance-limited sound start (cull sounds beyond a range)**

- What the game does: TryStartSound reads per-sound flags for limiting by distance and ignoring max distance. When limiting is on it reads min and max distance, requires a position, computes the distance from the listener and decides whether to start the sound. Before the audio engine picks a sound to start it runs the polyphony test.
- What a mod could do: Make a sound audible at longer range, or never culled, for a particular sound class; or add a hook that drops sounds the mod considers unimportant.
- Suggested Luau API: `ribosome.on('audio.sound.start', fn) returning false to cull`.
- Access: hook. Value low, difficulty hard.
- Trust: Verified in code: the review read the cited function bodies. Review note: Read TryStartSound. Matches (distance cull using keys 0x12d2a4d4 limit flag, 0x6dd08218 ignore max, 0xf616b72 min, 0x3593710 max, listener from GetListenerTransform). Returns false to refuse the sound, so hooking its return is a way to veto sounds; it fills a caller record. Caveats: Read from source only, not tried in game. The TSV name and the file comment disagree for 00a28450; the file comment is used here. Return value meaning (start or cull) inferred from the code, not confirmed.
- Data: Keys: limitByDistance 0x12d2a4d4, ignoreMaxDistance 0x6dd08218, flag 0xba134192, min distance 0x0f616b72, max distance 0x03593710, surface id 0xed1f36d5.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::System::TestRunTimePolyphonyCounters | 0x00a28450 | 0x00a28410 | equivalent | src/game/SPAudio/AudioSystem.cpp:7668 |
| EA::Audio::System::StartSoundFromCommand | 0x00a28120 | 0x00a280e0 | equivalent | src/game/SPAudio/AudioSystem.cpp:7550 |

**Start a positional voice from a property list, with an age cutoff**

- What the game does: SPAudioVoiceManagerEAPD::StartVoice builds a voice from a sound id and an instance id, reads an optional position (x, y, z property keys 0x50c5d65..67, falling back to the group's stored position), attaches the voice to its group, copies remaining properties onto the voice, and finishes it. Requests older than gMaxAge (2.0 seconds) are dropped.
- What a mod could do: Hook voice starts to log or replace sounds; pass custom positional properties on a voice; a mod could tune how stale voice requests are treated if the constant were exposed.
- Suggested Luau API: `audio.onVoiceStart(fn(soundId, instanceId, props)); audio.startVoice(soundId, {x=, y=, z=})`.
- Access: hook, call. Value low, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: Read StartVoice. Matches: drops requests older than gMaxAge, position from keys 0x50c5d67/66/65 (or the group's), attaches to group, copies properties, Finish(time). Value lowered as it is an internal voice-manager path. Caveats: Read from source only. The meaning of the instance id and the two lookup keys is inferred from the call sites, not confirmed. The 2-second age cutoff is a constant baked into the code.
- Data: Position property keys 0x50c5d67 (x), 0x50c5d66 (y), 0x50c5d65 (z); voice key constants 0x3f51892 and 0x21407ee; failure event id 0x3a129ee; gMaxAge = 2.0 (source line 12, address 0x013f1298).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SPAudioVoiceManagerEAPD::StartVoice | 0x00a46160 | 0x00a46130 | equivalent | src/game/SPAudio/SPAudioVoiceManagerEAPD.cpp:337 |
| SPAudioVoiceManagerEAPD::SPAudioVoiceManagerEAPD | 0x00a465b0 | 0x00a46580 | exact | src/game/SPAudio/SPAudioVoiceManagerEAPD.cpp:416 |

**Ask whether a voice is still playing**

- What the game does: IsVoicePlaying forwards a voice id to the EAPD audio system and returns whether that voice is still active.
- What a mod could do: Wait for a sound to finish before starting the next step of a scripted sequence, or avoid restarting a sound that is still going.
- Suggested Luau API: `audio.isPlaying(voiceHandle) returns bool`.
- Access: call. Value low, difficulty easy.
- Trust: Name-only: the review judged this from function names, signatures and the first-pass text, and did not open the code. Caveats: Read from source only. GetAudioTime derives the audio clock from a global at 0x013f1160 and a sample offset; its exact unit is not verified.
- Data: Voice id is the handle returned by StartVoice.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SPAudioVoiceManagerEAPD::IsVoicePlaying | 0x00a460b0 | 0x00a46080 | exact | src/game/SPAudio/SPAudioVoiceManagerEAPD.cpp:308 |
| GetAudioTime | 0x00a45fd0 | 0x00a45fa0 | exact | src/game/SPAudio/SPAudioVoiceManagerEAPD.cpp:263 |

**Sound playback tick and the finish condition**

- What the game does: Sound::Tick adds dt to elapsed time, updates the envelope, and finishes the sound when the envelope reaches phase 6 or the sound is paused for all indices when its flag 0x40 is set. Sound::TickInternal and the envelope code do the rest. Sound::Release frees the object when the sound is done.
- What a mod could do: Know when a sound ends (for a hook that runs after a line of dialogue or a music cue), or know its elapsed time, without polling the audio engine.
- Suggested Luau API: `ribosome.on('audio.sound.finished', fn)`.
- Access: event. Value medium, difficulty hard.
- Trust: Verified in code: the review read the cited function bodies. Review note: Read RetailAudioSound::TickImpl. It adds dt, updates the envelope and stops the sound (FinalStop) when envelope phase is 6 or the sound is paused for all, only when flag 0x40 is set. Lowered value and raised difficulty: this runs on the audio thread and is not a clean 'finished' event, and it is only the flag-0x40 path. Caveats: Read from source only. Runs on the audio worker thread so any Luau callback must be marshalled. Only sounds with flag 0x40 end this way; other sounds may stop through other paths.
- Data: Envelope phase 6 is the end state; flag 0x40 is the stop-on-finish flag.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::Sound::Tick | 0x00a1b230 | 0x00a1b1b0 | exact | src/game/SPAudio/AudioSound.cpp:1042 |
| EA::Audio::Sound::TickInternal | 0x00a1c710 | 0x00a1c690 | equivalent | src/game/SPAudio/AudioSound.cpp:1318 |
| EA::Audio::Envelope::Update | 0x00a1b100 | 0x00a1b080 | exact | src/game/SPAudio/AudioSound.cpp:984 |
| EA::Audio::Envelope::Value | 0x00a1b020 | 0x00a1afa0 | exact | src/game/SPAudio/AudioSound.cpp:938 |
| EA::Audio::Sound::Release | 0x00a37c10 | 0x00a37bc0 | exact | src/game/SPAudio/AudioSound.cpp:2765 |

**Pause and resume a single sound, and what stays audible while paused**

- What the game does: Sound::Pause pauses a sound (with an index and a level), and PausedIgnoring reports whether a sound ignores a given pause index. RunningAttenuation exposes the current attenuation. Sounds with the low-gain exempt flag keep running.
- What a mod could do: Exempt a sound from a group pause, or pause one specific sound (a single voice line, a boss theme).
- Suggested Luau API: `ribosome.audio.pause(soundId, true)`.
- Access: call. Value low, difficulty easy.
- Trust: Name-only: the review judged this from function names, signatures and the first-pass text, and did not open the code. Caveats: Read from source only, not tried in game. The meaning of the pause index values is not fully traced.
- Data: Pause index argument; flag bits in mFlags (0x40, 0x400, 0x1000 used in this batch).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::Sound::Pause | 0x00a1bf50 | 0x00a1bed0 | exact | src/game/SPAudio/AudioSound.cpp:1152 |
| EA::Audio::Sound::PausedIgnoring | 0x00a1ae00 | 0x00a1ad80 | exact | src/game/SPAudio/AudioSound.cpp:863 |
| EA::Audio::Sound::RunningAttenuation | 0x00a1ae90 | 0x00a1ae10 | exact | src/game/SPAudio/AudioSound.cpp:887 |

**Get and set properties on a live sound**

- What the game does: Sound::SetProperty and SetPropertyInternal write a named or hashed property on a sound (typed variants for float, bool, and so on), GetPropertyInternal reads it back, and SetData loads the sound's data block. CommitAllProperties pushes pending values to the primitives.
- What a mod could do: Change volume, pitch or looping on a sound that is already playing, from a mod.
- Suggested Luau API: `ribosome.audio.setProperty(soundId, 'gain', 0.5)`.
- Access: write-field. Value low, difficulty medium.
- Trust: Name-only: the review judged this from function names, signatures and the first-pass text, and did not open the code. Caveats: Read from source only, not tried in game. SetProperty is marked complete-not-exact. Writes must be committed on the audio thread.
- Data: Property keys are 32-bit hashes; types are float, bool and uint32.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::Sound::SetProperty | 0x00a1d830 | 0x00a1d7b0 | complete-not-exact | src/game/SPAudio/AudioSound.cpp:1698 |
| EA::Audio::Sound::SetPropertyInternal | 0x00a1d9c0 | 0x00a1d940 | equivalent | src/game/SPAudio/AudioSound.cpp:1735 |
| EA::Audio::Sound::GetPropertyInternal | 0x00a1d400 | 0x00a1d380 | exact | src/game/SPAudio/AudioSound.cpp:1566 |
| EA::Audio::Sound::SetData | 0x00a1d310 | 0x00a1d290 | exact | src/game/SPAudio/AudioSound.cpp:1537 |
| EA::Audio::Sound::CommitAllProperties | 0x00a1d080 | 0x00a1d000 | exact | src/game/SPAudio/AudioSound.cpp:1500 |

**Creature sounds, both attached and independent**

- What the game does: StartCreatureSound plays a creature sound attached to the creature, and StartIndependentSound plays one not tied to a creature.
- What a mod could do: Play a sound from a creature, or swap a creature's sound.
- Suggested Luau API: `game.creature.playSound(c, soundId)`. The sketch is invented; the sound IDs were not read.
- Access: call. Value low, difficulty easy.
- Trust: Name-only: the review judged this from function names, signatures and the first-pass text, and did not open the code. Review note: Skimmed StartCreatureSound/StartIndependentSound: they iterate the creature's body parts and ask the audio system for a handle per part. api_sketch is invented. Caveats: Sound IDs are not read. Needs testing in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureBase::StartCreatureSound | 0x00c1d640 | 0x00c1d7a0 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:14189 |
| SP::cSPCreatureBase::StartIndependentSound | 0x00c1db40 | 0x00c1dca0 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:14278 |

**Animation events play sounds and footsteps at event locations**

- What the game does: PlaySound takes a sound name and a bone index with a position vector and plays the sound for the creature. PlayFootstep transforms a body's center by the creature rotation and position to find the world point, then plays a footstep with a volume. ComputeEventLocationData and ComputeEventLocationState choose where an event happens (bone, position, or context), with randomization, and CheckEventLocationType and ContextFilterEventLocationData filter events by location type and context.
- What a mod could do: Play a custom sound when a creature takes a step or fires an animation event, add footstep sounds to a creature with unusual feet, and change which bone or spot an event plays from.
- Suggested Luau API: `ribosome.on('creature.footstep', function(e) e.volume = 0.5 end); game.creature(c):playSound(name, bone)`. The sketch is invented; Ribosome has no creature footstep event.
- Access: hook, call, event. Value medium, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: Read PlaySound and PlayFootstep. PlaySound sends the 0x3475365 message with the name, a handle, a position, and for names starting with 'v' extra voice parameters (0x39f9e01 voice id, 0x39f9e0f radius); names starting with 'foot' add stride data and need creature->mCanPlayFootstep. PlayFootstep spawns two possible footstep effects (0x2d4adb36, 0xdcae75d5) with the sound range, then plays 'foot_step' through PlaySound. Creature struct offsets (mQuat, mBrainLevel) come from the header and are not verified. Not exposed as a Luau event; the sketch is invented. Caveats: Decompiled logic only; not tested in game. Creature struct field names/offsets come from the decompile headers. PlayFootstep also spawns visual effects, not just a sound. Sound names are not hashes here (strings).
- Data: Event flags and location tables; sound name strings; creature bone index; body center and creature quaternion/position fields (mQuatW..Z, mPosition, mCenter)

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::PlaySound | 0x009a5090 | 0x009a4fa0 | equivalent | src/game/SPCreatureAnim/animation_events.cpp:476 |
| nSPCreatureAnim::PlayFootstep | 0x009a6a00 | 0x009a6910 | equivalent | src/game/SPCreatureAnim/animation_events.cpp:1065 |
| nSPCreatureAnim::ComputeEventLocationData | 0x009a5650 | 0x009a5560 | equivalent | src/game/SPCreatureAnim/animation_events.cpp:570 |
| nSPCreatureAnim::ComputeEventLocationState | 0x009a59e0 | 0x009a58f0 | equivalent | src/game/SPCreatureAnim/animation_events.cpp:707 |
| nSPCreatureAnim::CheckEventLocationType | 0x009a47e0 | 0x009a46f0 | exact | src/game/SPCreatureAnim/animation_events.cpp:253 |
| nSPCreatureAnim::ContextFilterEventLocationData | 0x009a4890 | 0x009a47a0 | exact | src/game/SPCreatureAnim/animation_events.cpp:292 |

### Volume, mute, stop and output settings

The game keeps volume, mute, speaker mode and sound quality in a global preference list, and the audio system has calls to stop or mute everything. These are the cheapest audio controls to hand to a script.

**Volume, speaker mode, quality and mute preferences (audio options)**

- What the game does: cAudioPreferences stores volume per category (keys 0xADED51D5, 0x8BDD39EC, 0x09A0474A, 0x3AF239C4), speaker mode, sound quality, and mute. SetVolume also records the new value to the audio event bus on fixed bus keys (for 0x3AF239C4 it records to three buses). Init replays stored volumes at start.
- What a mod could do: Read or set the music/effects/voice volume from a script (for example duck the music in a menu), mute, read speaker mode and sound quality. The options screen restores two of these (0xaded51d5 and 0x3af239c4) when it opens.
- Suggested Luau API: `audio.getVolume(key) / audio.setVolume(key, v) / audio.isMuted()`.
- Access: call, read-field, write-field. Value medium, difficulty easy.
- Trust: Verified in code: the review read the cited function bodies. Review note: Read GetVolume, SetVolume, GetSpeakerMode, GetSoundQuality, IsMuted. Property keys and the bus keys SetVolume records to match (0x8BDD39EC->0x48d40dfa, 0x09A0474A->0x18af3b80, 0x3AF239C4->three buses, 0xADED51D5->0x419c2c6e). Merged the audio-tab finding on the same object. Mute is stored under key 0x899EB157; quality key 0x7D8ED666 (default 3), speaker mode 0x49D4C74D. Static functions on a global sPrefs property list, so no object pointer is needed. Caveats: Category names behind the volume hash keys are not known. SetVolume only forwards to the audio buses for the four listed keys, and also writes the saved preference, so a temporary duck would overwrite the user's setting unless restored. GetVolume returns false if the key was never stored.
- Data: volume keys 0xADED51D5, 0x8BDD39EC, 0x09A0474A, 0x3AF239C4; bus keys 0x419c2c6e, 0x48d40dfa, 0x18af3b80, 0xeafa4162, 0x3db1ffe5, 0x19c4e8ab; target value key 0x25df0108

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Audio::cAudioPreferences::GetVolume | 0x00a411b0 | 0x00a41160 | exact | src/game/SPAudio/SPAudioPreferences.cpp:106 |
| SP::Audio::cAudioPreferences::SetVolume | 0x00a412c0 | 0x00a41290 | equivalent | src/game/SPAudio/SPAudioPreferences.cpp:171 |
| SP::Audio::cAudioPreferences::GetSpeakerMode | 0x00a41200 | 0x00a411b0 | exact | src/game/SPAudio/SPAudioPreferences.cpp:126 |
| SP::Audio::cAudioPreferences::GetSoundQuality | 0x00a41240 | 0x00a411f0 | exact | src/game/SPAudio/SPAudioPreferences.cpp:141 |
| SP::Audio::cAudioPreferences::IsMuted | 0x00a41280 | 0x00a41230 | exact | src/game/SPAudio/SPAudioPreferences.cpp:156 |
| SP::Audio::cAudioPreferences::Mute | 0x00a415f0 | 0x00a415c0 | equivalent | src/game/SPAudio/SPAudioPreferences.cpp:245 |
| SP::Audio::cAudioPreferences::SetSpeakerMode | 0x00a41410 | 0x00a413e0 | equivalent | src/game/SPAudio/SPAudioPreferences.cpp:197 |
| SP::Audio::cAudioPreferences::SetSoundQuality | 0x00a41500 | 0x00a414d0 | equivalent | src/game/SPAudio/SPAudioPreferences.cpp:221 |
| SP::Audio::cAudioPreferences::Init | 0x00a41010 | 0x00a40fc0 | exact | src/game/SPAudio/SPAudioPreferences.cpp:82 |
| SP::cAudioTab::Init | 0x005ffa30 | 0x005ffa40 | exact | src/game/SPEditors/SPUISettings.cpp:2321 |
| SP::cAudioTab::RestoreSettingsFromEntry | 0x005ff2d0 | 0x005ff370 | exact | src/game/SPEditors/SPUISettings.cpp:2170 |
| SP::cAudioTab::DoMessageTab | 0x005ffee0 | 0x005ffef0 | exact | src/game/SPEditors/SPUISettings.cpp:2426 |

**Stop all sounds and mute the engine**

- What the game does: StopAllSounds walks the live sound list and stops each one (with a bool parameter). MuteAll sets the mute state with two flags. Both are called from the settings and app code paths (the mute and init code near the end of AudioSystem.cpp).
- What a mod could do: Silence all game audio during a custom cutscene or menu, stop music on a mod-defined event, or mute when the window loses focus.
- Suggested Luau API: `ribosome.audio.stopAll() / ribosome.audio.mute(true)`.
- Access: call. Value high, difficulty easy.
- Trust: Verified in code: the review read the cited function bodies. Review note: StopAllSounds and MuteAll bodies read. MuteAll only applies the mute (virtual call at slot 0x1c) to objects whose property 0x9d554d95 is true, so it is not a total mute. StopAllSounds first collects objects from an intrusive list at this+0x157438 (offset unverified). Caveats: MuteAll only mutes list objects that report property 0x9d554d95 as true, so not every sound. bParam meaning not established. StopAllSounds collects from an intrusive list at +0x157438 (header offset, not independently verified). RequestStop at 00a1aef0 is per sound and not part of these. Read from source only.
- Data: StopAllSounds(bool param); MuteAll(bool bMute, bool bParam).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::System::StopAllSounds | 0x00a2be10 | 0x00a2bdb0 | complete-not-exact | src/game/SPAudio/AudioSystem.cpp:9032 |
| EA::Audio::System::MuteAll | 0x00a233b0 | 0x00a232f0 | equivalent | src/game/SPAudio/AudioSystem.cpp:5889 |
| EA::Audio::Sound::RequestStop | 0x00a1aef0 | 0x00a1ae70 | exact | src/game/SPAudio/AudioSound.cpp:899 |

**Speaker output mode (mono, stereo, 4.0, 5.1)**

- What the game does: ReadTuningValues reads the string 'dacoutputmode' and maps it to mono (0.0), stereo (1.0), quad '4.0' or surround '5.1' and pushes the result to the system with SetProperty on key 0x435b383. Unknown strings fall back to stereo.
- What a mod could do: Force a channel layout for testing or for a surround-setup mod; expose a speaker-mode choice in mod settings.
- Suggested Luau API: `ribosome.audio.setOutputMode('stereo')`.
- Access: tuning. Value low, difficulty easy.
- Trust: Verified in code: the review read the cited function bodies. Review note: SetProperty 0x435b383 mapping checked: 0->1 channel, 2->4, 3->6, default 1 (stereo); reading of dacoutputmode string exists at AudioSystem.cpp:8445. Caveats: Read from source only, not tried in game. Changing it at runtime may need a system restart; not verified.
- Data: tuning name dacoutputmode; property key 0x435b383; wide strings L"mono", L"stereo", L"4.0", L"5.1"

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::System::ReadTuningValues | 0x00a29be0 | 0x00a29ba0 | equivalent | src/game/SPAudio/AudioSystem.cpp:8408 |
| EA::Audio::System::SetProperty | 0x00a30460 | 0x00a30450 | equivalent | src/game/SPAudio/AudioSystem.cpp:10688 |

**Command-line switches for audio**

- What the game does: The audio initialisation reads command-line switches: -nosamplecache, -verboseaudio, -mono, -stereo, -4.0, -5.1, -silent and -nodefaultvox. The channel-mode switches are ignored when the saved preference for channel mode is present.
- What a mod could do: Document or add a launch option to run the game silently, with verbose audio logging, or in a chosen channel mode for testing.
- Suggested Luau API: `config only; no new call needed`.
- Access: read-field, write-field. Value low, difficulty easy.
- Trust: Verified in code: the review read the cited function bodies. Review note: Switch handling checked in cSystemSubobject::Init: nosamplecache, verboseaudio, mono/stereo/4.0/5.1 (ignored if preference 0x49d4c74d present), silent. nodefaultvox/nofocus/noSound not seen in that function. Caveats: Only the switches seen in Init were confirmed (nosamplecache, verboseaudio, mono, stereo, 4.0, 5.1, silent). nodefaultvox, nofocus, noSound are not in that function. Command line is read at startup only, so a Luau script cannot use it.
- Data: Switches: noSound, nofocus, nosamplecache, verboseaudio, mono, stereo, 4.0, 5.1, silent, nodefaultvox. Preference keys 0x49d4c74d (channel mode; value 4 gives quad, 5 gives 5.1) and 0x899eb157 (bool).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Audio::cSystem::Init | 0x00a43d30 | 0x00a43d00 | equivalent | src/game/SPAudio/SPAudioSystem.cpp:1455 |
| cAudioSystem::InitAT | 0x00a45130 | 0x00a45100 | equivalent | src/game/SPAudio/SPAudioSystem.cpp:1986 |
| SP::Audio::cSystem::PreInit | 0x00a42220 | 0x00a421f0 | exact | src/game/SPAudio/SPAudioSystem.cpp:1141 |

**Audio engine tuning values read from the config (stream pool, cache, eviction)**

- What the game does: ReadTuningValues reads a set of named tuning values from the audio configuration: stream pool size, buffer size and max requests, the time slice and age limit for removing unused resources, and the binary resource cache size in MB. A cache-size of zero is forced when the cache is disabled. Values are looked up by SymbolToId of the name string or by 32-bit hashed key.
- What a mod could do: Let a mod read or change stream pool and cache sizes (for example, to enlarge the cache for a sound-heavy mod) before the audio system is built, through the mod's own settings.
- Suggested Luau API: `ribosome.audio.tuning.get('BinaryResourceCacheSizeMB') / ribosome.audio.tuning.set(name, value) applied before audio init`.
- Access: tuning. Value medium, difficulty medium.
- Trust: Unchecked: the review did not re-read this; it rests on the first pass, which read the source only. Caveats: Read from source only, not tried in game. Whether the config is re-read after init is not shown in this batch. The 0x... keys with no name are not identified.
- Data: Names: streampoolnumstreams, streampoolbuffersize, streampoolmaxrequests, RemoveMostFrequentlyUnusedTimeSliceUSec, RemoveIfOlderThanSeconds, BinaryResourceCacheSizeMB. Hashed keys: 0x7188e63e (bool), 0xe8bc4932 (float), 0x4b2a3424 (string list), 0x7cb81a35 (list2), 0xed9f3a3d, 0xdcdf5a2d, 0xe25ce39d (uint32s).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::System::ReadTuningValues | 0x00a29be0 | 0x00a29ba0 | equivalent | src/game/SPAudio/AudioSystem.cpp:8408 |
| EA::Audio::System::Init | 0x00a252b0 | 0x00a25200 | equivalent | src/game/SPAudio/AudioSystem.cpp:6484 |

**Group pause (ref-counted) for a category of sounds**

- What the game does: Group::Pause(bool) keeps a pause counter (pause increments, unpause decrements, never below 0). Only when the count goes 0->1 or 1->0 it walks every member of the group's table and calls member vtable slot 3 with property id 0xb85523e5, value (float)pause and flag 1 (a set-property call). Sounds join groups by symbol (SubscribeToGroupsFromSymbol); ConnectPrimitive attaches a primitive to a group.
- What a mod could do: Pause all music or all ambience together from a mod, for example while a menu is open, without tracking each sound. Nested pauses are counted so they stack.
- Suggested Luau API: `ribosome.audio.group('music'):pause(true)`.
- Access: call. Value medium, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: Read Group::Pause. It counts nested pauses correctly, but what it sends to each member is a call through vtable slot 3 (a set-property call) with property id 0xb85523e5 and value 1.0/0.0 (third arg 1), not a generic 'pause' method. Which group objects exist and how to get one by name was not shown, so value and difficulty lowered. Caveats: Read from source only, not tried in game. Group names that exist in the game and how to reach a Group object (lookup by id through the system) were not identified. Slot 3 and the 0xb85523e5 meaning (pause property) are inferred from the decompiled call. Runs on the audio thread side.
- Data: Pause call message id 0xb85523e5 (sent to each member's virtual slot 3, with the flag and a 1).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::Group::Pause | 0x00a13650 | 0x00a135e0 | exact | src/game/SPAudio/AudioGroup.cpp:372 |
| EA::Audio::Group::ConnectPrimitive | 0x00a13fc0 | 0x00a13f50 | equivalent | src/game/SPAudio/AudioGroup.cpp:417 |
| EA::Audio::Sound::SubscribeToGroupsFromSymbol | 0x00a1f180 | 0x00a1f100 | equivalent | src/game/SPAudio/AudioSound.cpp:2357 |
| EA::Audio::Sound::UnsubscribeFromGroupsFromSymbol | 0x00a1f2b0 | 0x00a1f230 | equivalent | src/game/SPAudio/AudioSound.cpp:2392 |

**Submix tree (buses) and sound routing**

- What the game does: ConnectSubmixTree builds the bus hierarchy from a fixed set of ids. Submix::Init sets up a bus, Submix::SetProperty writes its properties, Submix::ConnectPrimitive attaches a primitive, Submix::Tick runs each bus per audio frame, and Sound::Route sends a sound to a bus.
- What a mod could do: Turn down or mute a whole bus (music, sfx) from a mod, add a send, or route a new sound category to its own bus.
- Suggested Luau API: `ribosome.audio.bus('music'):setGain(0.2)`.
- Access: write-field. Value low, difficulty medium.
- Trust: Name-only: the review judged this from function names, signatures and the first-pass text, and did not open the code. Caveats: Read from source only, not tried in game. Bus names are not identified in this batch. ConnectSubmixTree is complete-not-exact.
- Data: Submix ids from the fixed table (0x17c, 0xf1cc1687 used in ConnectSubmixTree).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::System::ConnectSubmixTree | 0x00a2a020 | 0x00a29fe0 | complete-not-exact | src/game/SPAudio/AudioSystem.cpp:8497 |
| EA::Audio::Submix::Init | 0x00a2b7d0 | 0x00a2b770 | equivalent | src/game/SPAudio/AudioSystem.cpp:8870 |
| EA::Audio::Submix::SetProperty | 0x00a2fe30 | 0x00a2fdd0 | equivalent | src/game/SPAudio/AudioSystem.cpp:10540 |
| EA::Audio::Submix::ConnectPrimitive | 0x00a2ffe0 | 0x00a2ff80 | equivalent | src/game/SPAudio/AudioSystem.cpp:10594 |
| EA::Audio::Submix::Tick | 0x00a2fac0 | 0x00a2fa60 | equivalent | src/game/SPAudio/AudioSystem.cpp:10427 |
| EA::Audio::Sound::Route | 0x00a1e1d0 | 0x00a1e150 | exact | src/game/SPAudio/AudioSound.cpp:1983 |

**Sound type priority table (SetTypePriority and the default priorities)**

- What the game does: SetTypePriority(type, priority) writes into a hashed map of sound types. InitDefaultPriorities seeds types 0x3055f61, 0x2b9f662, 0x1a527db with 0,1,2; SetupTypePriorities also seeds 0x22d2c83 with 3. A separate per-sound check, ShouldPauseForLowGain, pauses a sound whose gain is below its priority unless its low-gain-exempt flag (0x1000) is set.
- What a mod could do: Change which sound categories are kept when the engine is busy.
- Suggested Luau API: `native: call SetTypePriority(type, n) (0x00a2f180)`.
- Access: write-field. Value low, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: Read SetTypePriority, InitDefaultPriorities, SetupTypePriorities, ShouldPauseForLowGainImpl. Merged with the SetupTypePriorities finding: InitDefaultPriorities seeds 3 types (0x3055f61=0, 0x2b9f662=1, 0x1a527db=2); SetupTypePriorities (0x00a42310) seeds those plus 0x22d2c83=3. ShouldPauseForLowGain compares gain to the sound's mPriority field and the exemption flag 0x1000; that mPriority is the type priority is assumed, not shown. Value lowered: no evidence these priorities decide which sound is dropped by polyphony. Caveats: Read from source only. Which game sound types the four hashes are, and whether the map feeds the low-gain check, were not established. Called on the audio thread.
- Data: Default type hashes 0x03055f61 -> 0, 0x02b9f662 -> 1, 0x01a527db -> 2 (the names of these types are not known from this batch); sound type key 0x51997db2; exempt flag 0x1000 set from key 0xd1daef42.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::System::SetTypePriority | 0x00a2f180 | 0x00a2f120 | exact | src/game/SPAudio/AudioSystem.cpp:10329 |
| EA::Audio::System::SetupTypePriorities | 0x00a2f1a0 | 0x00a2f140 | exact | src/game/SPAudio/AudioSystem.cpp:10335 |
| EA::Audio::Sound::ShouldPauseForLowGain | 0x00a1af80 | 0x00a1af00 | exact | src/game/SPAudio/AudioSound.cpp:920 |
| SP::Audio::cSystem::SetupTypePriorities | 0x00a42310 | 0x00a422e0 | exact | src/game/SPAudio/SPAudioSystem.cpp:1173 |
| cSystem::Engine | 0x00a42350 | 0x00a42320 | exact | match/slices/s00a41c40/s00a41c40.cpp |
| cAudioSystem::SetTypePriority | 0x00a42360 | 0x00a42330 | exact | match/slices/s00a41c40/s00a41c40.cpp |

**Per-type voice limits for sounds**

- What the game does: Each sound has a type that picks one of several polyphony pools (XAS, MP3, Vox, Footsteps). Before a sound starts, UpdateAndTestRunTimePolyphonyForSound checks the sound's span against its pool count and the pool's maximum; if the pool is full the sound is refused. Vox (type 0x20681cd4) and footsteps (0x6f394b77) have their own counters and limits. Pool sizes come from tuning values read from four 3-entry arrays, one per pool group.
- What a mod could do: Raise the number of footsteps or vox sounds that can play at once for a crowded scene, or lower it for performance; read the current polyphony counts to show diagnostics; refuse or allow a sound type from a hook.
- Suggested Luau API: `audio.setPolyphonyLimit(poolName, n); audio.getPolyphony(poolName)`.
- Access: tuning, read-field, write-field, hook. Value medium, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: Read UpdateAndTestRunTimePolyphonyForSound and ResolveCurve. Pool selection (type 0,4 -> XAS; 1,5,6,7 -> MP3; sound type 0x20681cd4 Vox, 0x6f394b77 Footsteps) and the refusal rule are correct. Counters and limits live in the system struct (mnPolyphonyXAS/MP3/Vox/Footsteps, mnMaxXAS/Vox...), initialised to -1 at line 2265; those field offsets come from a header comment and were not confirmed from function bodies. ReadTuningValues (0x00a43a50) is in the list only because it calls ReadPolyphonyCounters; the claim of 'four 3-entry arrays' was not verified. Caveats: Read from source only. Field offsets of the limit counters (+0x15bc.. in a header comment) are not confirmed; hook UpdateAndTestRunTimePolyphonyForSound by address to veto or allow a sound rather than writing the fields. The per-pool key to limit mapping was not verified. Runs on the audio thread.
- Data: Tuning group keys 0x4f76ed4a, 0xa6c8bfcc, 0xe91c6f7e, 0x8750500d (each read as 3 values, the 4th slot taken from an index); sound type keys 0x20681cd4 (vox) and 0x6f394b77 (footsteps); mnMaxXAS, mnMaxMP3, mnMaxVox, mnMaxFootsteps and matching polyphony counters on mSystem; magic 0xa852cbd1 short-circuits ResolveCurve.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Audio::cSystem::UpdateAndTestRunTimePolyphonyForSound | 0x00a424e0 | 0x00a424b0 | equivalent | src/game/SPAudio/SPAudioSystem.cpp:1230 |
| cAudioSystem::ResolveCurve | 0x00a423a0 | 0x00a42370 | exact | src/game/SPAudio/SPAudioSystem.cpp:1182 |
| SP::Audio::cSystem::ReadPolyphonyCounters | 0x00a42cb0 | 0x00a42c80 | exact | src/game/SPAudio/_at_00a42cb0.cpp:290 |
| cAudioSystem::ReadTuningValues | 0x00a43a50 | 0x00a43a20 | exact | src/game/SPAudio/SPAudioSystem.cpp:1434 |

### Listener, distance and spatial sound

The listener follows the camera, with several modes. The game posts a message when it moves, and falloff is computed by a few small functions that can be hooked.

**Listener position and orientation follow the camera**

- What the game does: cListener::Update takes the camera location and basis vectors from the viewer. It picks the listener point in one of several modes: static microphone, a boom mode that places the listener partway between the camera and an anchor point (using a boom response curve and a listener offset), or a plain offset from the camera. Modes are identified by 0x1654c00 (cell-microphone anchor) and 0x1654c01, 02, 04, 05, 10 (boom). When the listener changes, it posts message 0x20c089c with the position and a 3x3 matrix, and sets listener slots 0 and 1 on the audio system. Also: GetListenerVectors copies the camera position, look, up and right vectors held by the audio system. GetDistance returns the distance from the camera to a point, with an alternate calculation when the effective-gain debug flag is set.
- What a mod could do: Subscribe to listener changes to drive a custom effect or HUD; read the position the sound system uses; change the listener offset or boom behaviour for a cinematic camera. Compute distance-based effects or volume for a scripted object using the same camera-relative distance the audio engine uses.
- Suggested Luau API: `ribosome.on('audio.listener', fn(pos, matrix)); audio.setListenerOffset(x, y, z)`.
- Access: event, read-field, write-field, call. Value medium, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: Update checked: posts 0x20c089c with position and 3x3 matrix, sets listener slots 0 and 1. The 0x1654c0x values are compared against app->GetCurrentMode() (they are game/app mode ids, not audio-specific); 0x1654c00 uses the cell microphone position as anchor, 01/02/04/10 force boom, 05 only when audio system mode==1. mListenerOffset and mbEnableBoom field offsets are from the header and unverified. Merged with the audio-system camera vector getters. Re-rated high to medium. Caveats: Mode ids 0x1654c00..10 are the game current-mode values compared in cListener::Update; mbEnableBoom/mbStaticMic/mListenerOffset offsets come from the header, not verified against the body. The listener message is fired only when position or matrix changed. GetListenerVectors/GetDistance (00a42750, 00a42ad0) simply read mSystem camera fields (GetDistance returns 0 when mb15bbf0 is false).
- Data: Message 0x20c089c (listener pos + matrix); shutdown posts -9999 values to messages 0x2b0c259, 0x22d1adc, 0x248975f, 0x2489766, 0x248976a, 0x52d9bab, 0x539a4ce, 0x539a4cf; mode ids 0x1654c00, 0x1654c01, 0x1654c02, 0x1654c04, 0x1654c05, 0x1654c10; listener offset is a 3-float member; curve objects CurveBoom and CurveOffset.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cListener::Update | 0x00a3bc70 | 0x00a3bc20 | equivalent | src/game/SPAudio/_at_00a30000.cpp:950 |
| cListener::Shutdown | 0x00a3bb60 | 0x00a3bb10 | exact | src/game/SPAudio/_at_00a30000.cpp:933 |
| cAudioSystem::GetListenerVectors | 0x00a42750 | 0x00a42720 | exact | src/game/SPAudio/SPAudioSystem.cpp:1324 |
| cAudioSystem::GetDistance | 0x00a42ad0 | 0x00a42aa0 | equivalent | src/game/SPAudio/SPAudioSystem.cpp:1394 |

**Set listener and sound positions in 3D**

- What the game does: System::SetListenerPositionOrientation stores the listener transform (position and orientation basis) that spatial sounds measure against. System::SetSoundPosition sets the position of a sound by id. EmitterSndPlayer::CommitPosition converts a world position into listener-relative coordinates (a rotated offset and distance) and writes the derived values into the voice properties.
- What a mod could do: Move the listener to a custom camera or follow a creature, place a sound at any world point, or emit sounds from a moving object. Positions could be driven each frame from game.objects() positions.
- Suggested Luau API: `ribosome.audio.setListener({pos, forward, up}) / ribosome.audio.setSoundPosition(id, x, y, z)`.
- Access: write-field. Value medium, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: Read the cited functions. 0x00a20a40 is actually Sys::SetSlot(idx, a, b): it stores a vector in slot idx and sends a message (0x3992099 with 0x490d2eb index, 0x3abafae position, 0x39e41fc second vector); calling it 'listener position and orientation' is the dev name given but the body shows an indexed slot with position and a second vector. 0x00a20990 (SetSoundPosition) writes three float properties 0x50c5d67, 0x50c5d66, 0x50c5d65 to the sound's object in the order a, b, c, so the argument order maps to z, y, x of the keys or the keys are not x,y,z in that order. Caveats: Read from source only, not tried in game. SetSlot's second argument is a vector/basis, not confirmed to be orientation. Argument-to-axis order in SetSoundPosition is reversed relative to the key numbers (0x50c5d67 gets the first argument); verify in game. Threading: calls write into audio state, queue them rather than calling directly where possible. Coordinate space unconfirmed.
- Data: Listener transform read via GetListenerTransform(surface id); dirty flags 0x30 and 0x40 in the emitter; position is a 3-float vector

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::System::SetListenerPositionOrientation | 0x00a20a40 | 0x00a209b0 | exact | src/game/SPAudio/AudioSystem.cpp:4804 |
| EA::Audio::System::SetSoundPosition | 0x00a20990 | 0x00a20900 | exact | src/game/SPAudio/AudioSystem.cpp:4780 |
| EA::Audio::EmitterSndPlayer::CommitPosition | 0x00a12770 | 0x00a126f0 | equivalent | src/game/SPAudio/AudioEmitterSndPlayer.cpp:1261 |
| EA::Audio::Sound::CalculateDistanceToListener | 0x00a1c290 | 0x00a1c210 | exact | src/game/SPAudio/AudioSound.cpp:1244 |

**Listener tuning switches with game mode messages**

- What the game does: cListener::HandleMessage maps incoming message ids to a tuning id: 0x022d1adc carries a mode tag at offset +8 (0x01654c00 maps to 0xbba5a414, 0x01654c01 to 0x1f401827, 0x01654c02 to 0x13a11a34, 0x01654c04 to 0xa21a6196, 0x01654c10 to 0xdb193f1e, 0x02ccd1d2 to 0x12ef46b8). 0x0248975f maps to 0x608310c6, 0x02489766 to 0xa602a723, 0x0248976a to 0x12ef46b8. 0x0539a4ce sets a pending state. Changing the tuning id re-reads the listener's tuning values. Also: Message 0x052d9bab carries a cMicrophoneMessage with x, y and z and copies them into the listener's cell microphone position.
- What a mod could do: Force a listener tuning set for a mode or test; add a new mode-to-tuning mapping. Read where the audio microphone is, for example to place extra sounds at the camera-equivalent point.
- Suggested Luau API: `audio.listener.setTuning(id) ; audio.listener.micPosition()`.
- Access: message, tuning, write-field. Value medium, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: Tuning-id table in cListener HandleMessage matches the finding exactly; merged with cell microphone message finding. Caveats: The message-to-tuning table is from code; what each tuning set sounds like is not known. Read from code only.
- Data: message ids 0x022d1adc, 0x0248975f, 0x02489766, 0x0248976a, 0x0539a4ce, 0x0539a4cf, 0x02b0c259 (reload), 0x052d9bab (cell microphone); tuning ids listed above

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Audio::cListener::HandleMessage | 0x00a3c830 | 0x00a3c7e0 | exact | src/game/SPAudio/SPAudioListener.cpp:122 |
| SP::Audio::cListener::ReadTuningValues | 0x00a3c5a0 | 0x00a3c550 | exact | match/slices/s00a3bc70/s00a3bc70.cpp |
| SP::Audio::cListener::Init | 0x00a3c710 | 0x00a3c6c0 | exact | src/game/SPAudio/SPAudioListener.cpp:89 |
| cListener::SetTuningId | 0x00a3c800 | 0x00a3c7b0 | exact | src/game/SPAudio/SPAudioListener.cpp:107 |

**Distance rolloff formula for sound gain**

- What the game does: ComputeGainAttenuation returns 1 when the distance is inside the minimum distance (or rolloff is zero), and otherwise 1 / (rolloff * (distance / minDistance - 1) + 1). An optional scale divides the distance first. maxDistance is passed in but unused in the formula.
- What a mod could do: Replace the falloff for a sound class (flatter for music, steeper for ambience) by changing the rolloff or min/max distances, or by hooking the function to return a different gain.
- Suggested Luau API: `ribosome.hook('EA::Audio::Sound::ComputeGainAttenuation', fn) or sound.setRolloff(id, value)`.
- Access: hook. Value medium, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: Formula in ComputeGainAttenuationImpl matches: 1 if dist < minDist or rolloff==0, else 1/((dist/minDist-1)*rolloff+1), maxDist unused. Caveats: Read from source only, not tried in game. The formula is read directly from the code; the hook signature (this-pointer convention) is not checked. The Impl naming suggests a virtual wrapper that may be called from other paths too.
- Data: Property keys for min distance 0x0f616b72 and max distance 0x03593710 (same keys in TryStartSound); rolloff and scale are arguments.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::Sound::ComputeGainAttenuation | 0x00a1afb0 | 0x00a1af30 | exact | src/game/SPAudio/AudioSound.cpp:926 |

**Sound distance attenuation and response curves**

- What the game does: cSound::ComputeGainAttenuation scales a distance by 1/e, returns 1 inside threshold c, 0 beyond d, and otherwise a response-curve value over (t - c) / (d - c). ConfigureSound and CommitAllProperties push response-curve outputs into properties: curve 0x39f9e0f into 0x82beafe0, curve 0x39fb000 into 0x71bc3009 and 0x25df0108.
- What a mod could do: Change how far a sound carries, or make its gain or pitch follow a game value through a custom curve.
- Suggested Luau API: `audio.sound(id).setAttenuation(near, far) ; audio.sound(id).setCurve('gain', points)`.
- Access: hook, write-field, tuning. Value low, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: Read ComputeGainAttenuation and CommitAllProperties. Attenuation: scale distance by 1/e, 1 if distance < c (or b==0), 0 beyond d, else curve((t-c)/(d-c)); curve 0x39f9e0f -> 0x82beafe0, 0x39fb000 -> 0x71bc3009 / 0x25df0108 gated by flag bits 0x80000/0x100000/0x200000. Merged with the ResponseCurve finding (piecewise-linear lookup, not re-read). Value lowered: curves are data. Caveats: Meaning of curve inputs inferred from names. Another variant (RetailAudioSound::ComputeGainAttenuationImpl, 1/(t*rolloff+1)) exists, so which one the game uses per sound was not shown. Read from code only.
- Data: property keys 0x25df0108 (gain), 0x71bc3009, 0x82beafe0; curve sources 0x39f9e0f, 0x39fb000; flag bits 0x80000, 0x100000, 0x200000 on mFlags

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Audio::cSound::ComputeGainAttenuation | 0x00a41c40 | 0x00a41c10 | exact | src/game/SPAudio/SPAudioSound.cpp:296 |
| SP::Audio::cSound::ConfigureSound | 0x00a41b60 | 0x00a41b30 | exact | src/game/SPAudio/SPAudioSound.cpp:273 |
| SP::Audio::cSound::Start | 0x00a419c0 | 0x00a41990 | exact | src/game/SPAudio/SPAudioSound.cpp:219 |
| SP::Audio::cSound::SetPropertyInternal | 0x00a41a20 | 0x00a419f0 | exact | src/game/SPAudio/SPAudioSound.cpp:236 |
| SP::Audio::cSound::TickInternal | 0x00a41a70 | 0x00a41a40 | exact | src/game/SPAudio/SPAudioSound.cpp:246 |
| EA::Audio::ResponseCurve::GetOutputValue | 0x00a1a110 | 0x00a1a090 | exact | src/game/SPAudio/AudioResponseCurve.cpp:120 |
| EA::Audio::ResponseCurve::InitFromConfiguration | 0x00a1a9d0 | 0x00a1a950 | exact | src/game/SPAudio/AudioResponseCurve.cpp:348 |
| EA::Audio::ResponseCurve::SetResponseCurveData | 0x00a1a590 | 0x00a1a510 | equivalent | src/game/SPAudio/AudioResponseCurve.cpp:298 |
| EA::Audio::ResponseCurve data copy (ResponseCurveData array) | 0x00951bb0 | 0x00951b30 | exact | src/game/SPAudio/AudioResponseCurve.cpp:104 |

**Audio message handler: contexts, microphone flags, locale change, reinit**

- What the game does: The audio system registers 15 message ids with the game message server. HandlerRC::HandleMessage reacts to them: 0x279a5da, 0x279a67c and 0x279a680 switch the current audio context (to 1, 2 and 3); 0x1ee1006, 0x1ee100e, 0x1ee1007, 0x1ee1008, 0x1ee100f and 0x44edd9a/0x44edd9c toggle microphone-related flags; 0xf62ade posts 0x2b0c259 with three values, notifies the mix mode manager of a locale change, and updates three named settings; 0x6e0aae1 re-runs audio initialisation from a fresh command line and then posts 0x578f803.
- What a mod could do: Listen to context switches and locale changes; send 0x6e0aae1 to force an audio reinit from a script; react to the microphone flags for voice-chat style features.
- Suggested Luau API: `ribosome.on('audio.context', fn(ctx)); ribosome.post(0x6e0aae1)`.
- Access: message, event, call. Value medium, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: HandleMessage body matches the finding; the mic flag toggles only act when mbShowMic (a debug flag) is set, so those are not useful. Caveats: The 0x1ee1006..0x44edd9c microphone flag toggles only take effect when mbShowMic (debug) is set. Context ids 1/2/3 meaning unknown. The three named settings on locale change are not identified.
- Data: kanAudioMessageIDs: 0x7f0907ce, 0xf62ade, 0x2b0c259, 0x20c089c, 0x279a5da, 0x279a67c, 0x279a680, 0x1ee1006, 0x1ee1007, 0x1ee1008, 0x1ee100e, 0x1ee100f, 0x44edd9a, 0x44edd9c, 0x6e0aae1. Also posted: 0x2b0c259 (locale values 0x3475385, 0x4362059, 0x4362049), 0x578f803 (after reinit). Context values are stored in mSystem.mpCurrentContext and mnCurrentContextAT.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Audio::cSystem::HandleMessage | 0x00a44bb0 | 0x00a44b80 | equivalent | src/game/SPAudio/SPAudioSystem.cpp:1870 |
| SP::Audio::cSystem::SetCurrentContext | 0x00a426f0 | 0x00a426c0 | exact | src/game/SPAudio/SPAudioSystem.cpp:1309 |
| cAudioSystem::GetContextId | 0x00a42740 | 0x00a42710 | exact | src/game/SPAudio/SPAudioSystem.cpp:1318 |

**Audio system message handler (positional and parameter update messages)**

- What the game does: HandleMessage_00a21710 switches on message ids 0x00ff0f31, 0x00ff0ed1, 0x00ff0ee1, 0x00ff0f01, 0x01956125, 0x019aa8ab and 0x024255a9. Each case calls methods on the sound through its vtable with a hashed field key and the value taken from the message payload (ints, floats, and a 0x88 flags word for combined fields).
- What a mod could do: Post these messages from Luau to change a sound's parameters without a dedicated API, once the meanings are mapped.
- Suggested Luau API: `ribosome.audio.post(messageId, payload)`.
- Access: message. Value low, difficulty hard.
- Trust: Unchecked: the review did not re-read this; it rests on the first pass, which read the source only. Caveats: Read from source only, not tried in game. The semantic meaning of each message id (position, volume, pitch, and so on) is inferred from the field keys and not confirmed. Message payload layout is read from byte offsets (0x8, 0x10, 0x18, 0x30, 0x88).
- Data: Message ids 0x00ff0f31, 0x00ff0ed1, 0x00ff0ee1, 0x00ff0f01, 0x01956125, 0x019aa8ab, 0x024255a9. Field keys 0x03475373, 0x03475385, 0x03475391, 0x03475395, 0x03475398, 0x0347539c, 0x034753a0, 0x034753a4, 0x034753aa.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::System::HandleMessage | 0x00a21710 | 0x00a21650 | exact | src/game/SPAudio/AudioSystem.cpp:5240 |

### Ambience

Ambience layers are placed from tags around the camera on planet surfaces. A layer reports when its voice has finished.

**Ambience voice end notification**

- What the game does: cAmbienceLayer::Init registers a handler for message 0x3a127dc. HandleMessage clears mbPlaying when the message has subtype 0x3a129e8 and matches this layer's voice handle, so the layer knows its voice has finished.
- What a mod could do: Get an event when an ambient voice stops; restart a layer after it ends.
- Suggested Luau API: `audio.on('ambience.ended', fn(name))`.
- Access: message, event. Value medium, difficulty easy.
- Trust: Verified in code: the review read the cited function bodies. Review note: HandleMessage matches the source exactly (message 0x3a127dc, subtype 0x3a129e8, voice handle clears mbPlaying). Caveats: Only this one subtype was read. Read from code only.
- Data: message 0x3a127dc, subtype 0x3a129e8, field mVoiceHandle

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Audio::cAmbienceLayer::HandleMessage | 0x00a34fa0 | 0x00a34f50 | exact | src/game/SPAudio/SPAudioAmbienceLayer.cpp:403 |

**Planet ambience layers and tag placement**

- What the game does: The ambience layer manager places ambience tags around the camera on the planet surface. Update runs each frame and does nothing while flag 8 is set. It computes a ring of sample points using response curves (sample radius and distance between points), and it hides ambience in the main menu, the editor and while no planet is active. InsertTag and InsertDynamicTag add tags, and GenerateDynamicAmbienceTags builds tags from the planet's state. ReadTuningValues reads the layer tuning from the property lists. LoadLayer and SetupLayers load the layer data.
- What a mod could do: Add ambience tags for custom planets, change the sample radius, or hook the tag creation to change the planet's sound.
- Suggested Luau API: `game.audio.ambience.add_tag(pos, name); ribosome.on('ambience.update', fn(dt))`.
- Access: hook, write-field, tuning. Value medium, difficulty medium.
- Trust: Name-only: the review judged this from function names, signatures and the first-pass text, and did not open the code. Caveats: The sample-point generation and the dynamic tag rules are read from the code; the response curve values are data loaded at runtime and were not checked. Not tried in game.
- Data: Mode flags 2 (no surface), 4 (menu, editor or none), 8 (disabled). Game modes kNoActiveGameMode, kMainMenuMode, kEditorMode.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Audio::cAmbienceLayerManager::Update | 0x00e9f770 | 0x00e9f750 | equivalent | src/game/SPGonzago/SPAudioAmbienceLayerManager.cpp:1186 |
| SP::Audio::cAmbienceLayerManager::InsertTag | 0x00e9f9c0 | 0x00e9f9a0 | equivalent | src/game/SPGonzago/SPAudioAmbienceLayerManager.cpp:1259 |
| SP::Audio::cAmbienceLayerManager::InsertDynamicTag | 0x00e9f3d0 | 0x00e9f3b0 | equivalent | src/game/SPGonzago/SPAudioAmbienceLayerManager.cpp:1098 |
| SP::Audio::cAmbienceLayerManager::GenerateDynamicAmbienceTags | 0x00e9f480 | 0x00e9f460 | equivalent | src/game/SPGonzago/SPAudioAmbienceLayerManager.cpp:1113 |
| SP::Audio::cAmbienceLayerManager::LoadLayer | 0x00e9faa0 | 0x00e9fa80 | equivalent | src/game/SPGonzago/SPAudioAmbienceLayerManager.cpp:1281 |
| SP::Audio::cAmbienceLayerManager::SetupLayers | 0x00e9fca0 | 0x00e9fc80 | equivalent | src/game/SPGonzago/SPAudioAmbienceLayerManager.cpp:1349 |
| SP::Audio::cAmbienceLayerManager::ReadTuningValues | 0x00e9fd70 | 0x00e9fd50 | exact | src/game/SPGonzago/SPAudioAmbienceLayerManager.cpp:1376 |
| SP::Audio::cAmbienceLayerManager::RemoveTag | 0x00e9e2f0 | 0x00e9e2d0 | exact | src/game/SPGonzago/SPAudioAmbienceLayerManager.cpp:863 |
| SP::Audio::cAmbienceLayerManager::BuildCurrentAmbienceView | 0x00e9ea40 | 0x00e9ea20 | partial | - |

**Positional ambience layers with tuning and mute state**

- What the game does: cAmbienceLayer reads its tuning from a configuration: a name, a threshold (0xe0f9a433), a lerp duration (0x2bd62d35), a radius (0x2e65b70f), a sound name key (0x701ed91e) and a tag key (0x1e16cfe8). It builds the property names name_x, name_y, name_z and name_density. CalculateWeightedAveragePosition averages the positions of nearby tagged points around the listener (up to 8 weighted entries), and LerpVector3 moves the layer toward that target over time. UpdatePrimitives reads two primitive values: key 0xf8cbbf4c sets enabled, key 0xc1a03855 sets muted.
- What a mod could do: Move, mute or enable an ambient layer by name; tune its radius and threshold per area; read the weighted position the layer is using.
- Suggested Luau API: `audio.ambience.get(name).position / .setRadius(r) / .mute(true)`. The review found the sketch overstates what exists: positions are recomputed every frame.
- Access: tuning, read-field, write-field. Value medium, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: UpdatePrimitives checked: keys 0xf8cbbf4c (enabled) and 0xc1a03855 (muted) match. LerpVector3::SetDesired checked: it only stores a target and a speed. The position is recomputed from nearby tags every frame, so a script cannot just "move" a layer without hooking CalculateWeightedAveragePosition. Re-rated high to medium. Caveats: Position is recomputed each frame from the tag list, so writing the position is overwritten; to move a layer, hook the weighted-position function or add tags. The mute/enable values come from primitives updated every frame, so a script would have to override the primitive or the mbEnabled/mbMuted fields after UpdatePrimitives (offsets from the header are not verified). Tag semantics and density not traced. api_sketch positions/setRadius overstate what exists.
- Data: tuning keys 0xe0f9a433 threshold, 0x2bd62d35 lerp duration, 0x2e65b70f radius, 0x701ed91e sound name, 0x1e16cfe8 tag; primitive keys 0xf8cbbf4c enabled, 0xc1a03855 muted; name suffixes _x _y _z _density

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Audio::cAmbienceLayer::UpdatePrimitives | 0x00a34ee0 | 0x00a34e90 | exact | src/game/SPAudio/SPAudioAmbienceLayer.cpp:382 |
| SP::Audio::cAmbienceLayer::CalculateWeightedAveragePosition | 0x00a35150 | 0x00a35100 | equivalent | src/game/SPAudio/SPAudioAmbienceLayer.cpp:454 |
| EA::Audio::LerpT<rw::math::fpu::Vector3Template<float,0> >::SetDesired | 0x00a350d0 | 0x00a35080 | equivalent | src/game/SPAudio/SPAudioAmbienceLayer.cpp:434 |
| SP::Audio::cAmbienceLayer::EndUpdate | 0x00a35d20 | 0x00a35cd0 | exact | src/game/SPAudio/SPAudioAmbienceLayer.cpp:835 |
| SP::Audio::cAmbienceLayer::ReadTuningValues | 0x00a36490 | 0x00a36440 | exact | src/game/SPAudio/SPAudioAmbienceLayer.cpp:1089 |
| SP::Audio::cAmbienceLayer::Init | 0x00a36570 | 0x00a36520 | exact | src/game/SPAudio/SPAudioAmbienceLayer.cpp:1114 |

### Music

City music covers the Gonzago city music layer and the player-made music in the city music editor. The rest of the music is driven by the EAPD patch runtime and the mix modes (next section).

**Gonzago city music enable and player music**

- What the game does: cNPCCityMusic::SetGonzagoEnabled turns the Gonzago music layer on or off. Turning it on needs the layer to be non-zero in fade state, activates it with its subsystem, sets its fade and applies volume as the scale times the layer volume. Turning it off destroys the layer's effect. cPlayerCityMusic::FUN_00eac530 is the player-side counterpart.
- What a mod could do: Turn the city music layer on or off, or change its volume from script.
- Suggested Luau API: `game.audio.setGonzagoMusic(bool)`.
- Access: write-field, call. Value medium, difficulty easy.
- Trust: Name-only: the review judged this from function names, signatures and the first-pass text, and did not open the code. Caveats: Not tested in game. The meaning of Gonzago as a music layer is inferred from the code.
- Data: Fields mGonzagoActive, mGonzagoFade, mGonzagoVolume, mGonzagoScale

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cNPCCityMusic::SetGonzagoEnabled | 0x00eab860 | 0x00eab830 | exact | src/game/SPGonzago/_at_00ea0000.cpp:608 |
| SP::Audio::cPlayerCityMusic::FUN_00eac530 | 0x00eac530 | 0x00eac500 | equivalent | src/game/SPGonzago/_at_00ea0000.cpp:956 |
| cCityMusicViewer::Update | 0x00ea4520 | 0x00ea4500 | exact | match/slices/s00ea4520/s00ea4520.cpp |

**Procedural melody generation and note editing**

- What the game does: cPlayerCityMusic builds melodies: GenerateMelody fills the note list from the note distribution and the config's note limits, Randomize redoes it, AddNote and MoveNote edit it, and SelectRhythm, SelectInstrument and SelectAmbience pick the musical parts. PlayMelody and PlayNote drive playback, with SetNotePitch and SetNoteDuration as the per-note controls. Undo and Redo use a ring buffer of states. Message 0x69aa284 resets the player, 0x539a4cf sends it on, and 0xf62def reloads config.
- What a mod could do: Generate or insert notes from a mod, add a custom instrument or rhythm choice, or react to a melody being played.
- Suggested Luau API: `game.audio.city_music.generate(); game.audio.city_music.add_note(pitch, duration); ribosome.on('music.played', fn(melody))`.
- Access: call, message, write-field, read-field. Value medium, difficulty medium.
- Trust: Name-only: the review judged this from function names, signatures and the first-pass text, and did not open the code. Caveats: The audio playback path and the message sender are in other files. Ring buffer and undo details are not traced fully. Not tried in game.
- Data: Attribute names for save data: mName (0x511dfb9), mDescription (0x511dfc3), mVolumes (0x4d81cfe), mAmbienceHistory (0x4226180), mRhythm (0x4226186), mInstrument (0x4226189), mNotePitches (0x4e551ee), mNoteDurations (0x4f7c02d). Messages 0x69aa284, 0x539a4cf, 0xf62def, 0x41638ca (with subtype 0x620bba33 for a float value).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Audio::cPlayerCityMusic::GenerateMelody | 0x00eb0120 | 0x00eb00f0 | equivalent | src/game/SPGonzago/SPAudioPlayerCityMusic.cpp:2659 |
| SP::Audio::cPlayerCityMusic::AddNote | 0x00eaf510 | 0x00eaf4e0 | equivalent | src/game/SPGonzago/SPAudioPlayerCityMusic.cpp:2376 |
| SP::Audio::cPlayerCityMusic::MoveNote | 0x00eaf8d0 | 0x00eaf8a0 | equivalent | src/game/SPGonzago/SPAudioPlayerCityMusic.cpp:2498 |
| SP::Audio::cPlayerCityMusic::Randomize | 0x00eb0460 | 0x00eb0430 | equivalent | src/game/SPGonzago/SPAudioPlayerCityMusic.cpp:2739 |
| SP::Audio::cPlayerCityMusic::SelectAmbience | 0x00eadd60 | 0x00eadd30 | equivalent | src/game/SPGonzago/SPAudioPlayerCityMusic.cpp:1717 |
| SP::Audio::cPlayerCityMusic::SelectRhythm | 0x00eacdb0 | 0x00eacd80 | exact | src/game/SPGonzago/SPAudioPlayerCityMusic.cpp:1215 |
| SP::Audio::cPlayerCityMusic::SelectInstrument | 0x00eace30 | 0x00eace00 | exact | src/game/SPGonzago/SPAudioPlayerCityMusic.cpp:1228 |
| SP::Audio::cPlayerCityMusic::PlayMelody | 0x00eaceb0 | 0x00eace80 | exact | src/game/SPGonzago/SPAudioPlayerCityMusic.cpp:1241 |
| SP::Audio::cPlayerCityMusic::Start | 0x00ead6f0 | 0x00ead6c0 | exact | src/game/SPGonzago/SPAudioPlayerCityMusic.cpp:1478 |
| SP::Audio::cPlayerCityMusic::HandleMessage | 0x00eb12a0 | 0x00eb1270 | equivalent | src/game/SPGonzago/SPAudioPlayerCityMusic.cpp:3319 |
| SP::Audio::cPlayerCityMusic::Undo | 0x00eb0c30 | 0x00eb0c00 | exact | src/game/SPGonzago/SPAudioPlayerCityMusic.cpp:3023 |
| SP::Audio::cPlayerCityMusic::Redo | 0x00eb0c70 | 0x00eb0c40 | exact | src/game/SPGonzago/SPAudioPlayerCityMusic.cpp:3038 |

**City music editor, viewer and load and save dialogs**

- What the game does: The city music editor window (cCityMusicEditor) sets the music, toggles visibility, redraws, and handles messages. The viewer (cCityMusicViewer) shows music read-only. The load and save dialog (cCityMusicLoadSave) starts and stops, loads and saves music by key, and finishes saving. The note editor (cCityMusicNoteEditor) edits notes and tempo and loops the melody. Also: cCityMusicNoteEditor::SetSoundProperty steps the city music layer count up or down, applies the result to the city music object (layer on when the count is above 0), and updates the editor's checkbox.
- What a mod could do: Read or write user-made city music from a mod, or add menu items to the editor. Adjust city music layers from a script, or read the layer count.
- Suggested Luau API: `game.audio.city_music.load(key); game.audio.city_music.save(music)`.
- Access: call, write-field, event. Value low, difficulty medium.
- Trust: Unchecked: the review did not re-read this; it rests on the first pass, which read the source only. Caveats: Editor UI only. Not tried in game.
- Data: Editor sound IDs (DAT_01487198): 0x7d207f56, 0xf4d816a6, 0xe0bfc423, 0x72d22302, 0xe4e629b5, 0xf3cb8034. Message 0xf62def.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Audio::cCityMusicEditor::SetMusic | 0x00e9ffb0 | 0x00e9ff90 | exact | src/game/SPGonzago/SPAudioCityMusicEditor.cpp:543 |
| SP::Audio::cCityMusicEditor::HandleMessage | 0x00ea1710 | 0x00ea16f0 | exact | src/game/SPGonzago/SPAudioCityMusicEditor.cpp:1216 |
| SP::Audio::cCityMusicLoadSave::Load | 0x00ea20a0 | 0x00ea2080 | exact | src/game/SPGonzago/SPAudioCityMusicLoadSave.cpp:240 |
| SP::Audio::cCityMusicLoadSave::Save | 0x00ea2a60 | 0x00ea2a40 | equivalent | src/game/SPGonzago/SPAudioCityMusicLoadSave.cpp:594 |
| SP::Audio::cCityMusicNoteEditor::SetMusic | 0x00ea2d50 | 0x00ea2d30 | exact | src/game/SPGonzago/SPAudioCityMusicNoteEditor.cpp:71 |
| SP::Audio::cCityMusicNoteEditor::SetTempo | 0x00ea2f40 | 0x00ea2f20 | exact | src/game/SPGonzago/SPAudioCityMusicNoteEditor.cpp:125 |
| SP::Audio::cCityMusicNoteEditor::LoopMelody | 0x00ea3120 | 0x00ea3100 | exact | src/game/SPGonzago/SPAudioCityMusicNoteEditor.cpp:170 |
| SP::Audio::cCityMusicViewer::Redraw | 0x00ea4610 | 0x00ea45f0 | exact | src/game/SPGonzago/SPAudioCityMusicViewer.cpp:377 |
| SetSoundProperty | 0x00ea3040 | 0x00ea3020 | exact | src/game/SPGonzago/SPHerdEffects.cpp:83 |

**Procedural city music generator tuning**

- What the game does: The city music player reads its generator settings from a property list: number of ambiences, rhythms and instruments, maximum ambience layers, minimum and maximum notes, a note distribution array, beat increment and maximum beats, and a mouse-wheel increment. Reload applies changes and resets the undo buffer and regenerates the melody.
- What a mod could do: Change how the generative city music is built (note counts, rhythm variety, instrument count) without editing code.
- Suggested Luau API: `game.audio.city_music.config.max_notes = 16`.
- Access: tuning. Value low, difficulty easy.
- Trust: Name-only: the review judged this from function names, signatures and the first-pass text, and did not open the code. Caveats: Property IDs are hashes whose names are not in the file. Reload is marked complete-not-exact. Not tried in game.
- Data: Property IDs: 0x75b15a06 (ambiences), 0x8fe7e6ba (rhythms), 0xbafd17bb (instruments), 0x6679061f (max ambience layers), 0xed9e0342 (min notes), 0x81279214 (max notes), 0x2aa962c3 (note distribution array), 0x5f8dca10 (beat increment), 0xf01da328 (max beats), 0x7f7bb0f6 (mouse-wheel increment).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Audio::cPlayerCityMusicConfig::Reload | 0x00eb14c0 | 0x00eb1490 | complete-not-exact | src/game/SPGonzago/SPAudioPlayerCityMusicConfig.cpp:116 |
| SP::Audio::cPlayerCityMusicConfig::cPlayerCityMusicConfig | 0x00eb19e0 | 0x00eb19b0 | equivalent | src/game/SPGonzago/SPAudioPlayerCityMusicConfig.cpp:249 |

**Trixie sequencer: query shuffler and rhythm tracks**

- What the game does: The trixie object looks up a track by name. Given a query, it finds an entry in the track's shuffler or rhythm list and sends that entry's items out of the patch. With a count-only query it reports how many shuffler or rhythm entries the track has and sends that count out. Results go to outlets and end with a bang.
- What a mod could do: Read how many musical shuffle or rhythm variations a track has; pick a specific variation for a scripted musical moment.
- Suggested Luau API: `audio.track.count(trackName, 'shuffler'); audio.track.play(trackName, index)`.
- Access: call, read-field. Value low, difficulty medium.
- Trust: Name-only: the review judged this from function names, signatures and the first-pass text, and did not open the code. Caveats: Read from source only. The track data comes from patch data loaded elsewhere; the text of track names is not in this batch.
- Data: Track name lookup by symbol; the strings shuffler and rythm (misspelled in the source); query kinds 1 (float) and 2 (index); track offsets 0x10 (shufflers) and 0x24 (rhythms).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| trixie_read | 0x00a3f090 | 0x00a3f040 | equivalent | src/game/SPAudio/_at_00a30000.cpp:1385 |
| TrackList::FindByName | 0x00a3f050 | 0x00a3f000 | exact | src/game/SPAudio/_at_00a30000.cpp:1372 |

**Pixie presets and Trixie track lists as XML**

- What the game does: Pixie reads an XML pattrstorage document: each slot has a number and name, and pattr children carry name and value attributes. Pixie registers an Eapd class named pixie with read, list and use methods.
- What a mod could do: Write or edit mixer or preset state as XML; load a preset at run time.
- Suggested Luau API: `audio.presets.load(path) ; audio.presets.setAttr(slot, name, value)`.
- Access: read-field, write-field, call. Value low, difficulty medium.
- Trust: Name-only: the review judged this from function names, signatures and the first-pass text, and did not open the code. Caveats: Whether retail ships pixie XML is not confirmed here. Read from code only.
- Data: XML elements pattrstorage, slot, pattr; attributes number, name, value; Eapd symbols pixie, read, list, use, bang

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Audio::Pixie::Read | 0x00a3e930 | 0x00a3e8e0 | equivalent | src/game/SPAudio/SPAudioObjectPixie.cpp:681 |
| SP::Audio::Pixie::ReadSlot | 0x00a3e4c0 | 0x00a3e470 | equivalent | src/game/SPAudio/SPAudioObjectPixie.cpp:602 |
| SP::Audio::Pixie::Register | 0x00a3edb0 | 0x00a3ed60 | exact | src/game/SPAudio/SPAudioObjectPixie.cpp:808 |
| SP::Audio::pixie_new | 0x00a3ed00 | 0x00a3ecb0 | exact | src/game/SPAudio/SPAudioObjectPixie.cpp:758 |
| SP::Audio::Trixie::Read | 0x00a40a00 | 0x00a409b0 | equivalent | src/game/SPAudio/SPAudioObjectTrixie.cpp:910 |
| SP::Audio::Trixie::ReadTrack | 0x00a404d0 | 0x00a40480 | equivalent | src/game/SPAudio/SPAudioObjectTrixie.cpp:804 |
| SP::Audio::Trixie::Register | 0x00a40e80 | 0x00a40e30 | exact | src/game/SPAudio/SPAudioObjectTrixie.cpp:1015 |
| SP::Audio::trixie_use | 0x00a40cd0 | 0x00a40c80 | equivalent | src/game/SPAudio/SPAudioObjectTrixie.cpp:960 |

### Mix modes, mix events and curves

Mix modes pause or duck groups of sounds when the game changes state. Their ids are hashes, and the review could not say what each one sounds like.

**Message-driven mix mode table**

- What the game does: cMixModeManagerImpl::Init fills three tables that map message keys to mix mode ids (for example key 0x1654c05 to mode 0x69676f4d, key 0x1654c10 to 0xa7cf8068, key 0x2ccd1d2 to 0xf9fe9926). HandleMessage starts and stops modes: 0x22d1adc stops 0x3ed3bf9 and starts the mapped mode; mode 0xa7cf8068 chooses between 0x2d329d5f and 0x1a27f146 by reading game state field mValueD0; 0x212d3e7 resumes audio (SetPause 0) and starts 0x3ed3bf9; 0x248975f, 0x248976a and 0x2489766 switch the current context mode.
- What a mod could do: Start or stop a named audio mix mode from script; add a new message-to-mode mapping for a custom event; read which mode is active.
- Suggested Luau API: `audio.mixMode.start(id) ; audio.mixMode.stop(id) ; audio.mixMode.active(id) ; audio.mixMode.bind(messageKey, modeId)`.
- Access: message, call, hook, tuning. Value medium, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: Init tables and HandleMessage cases match the source (0x22d1adc stops 0x3ed3bf9 then starts the mapped mode; 0xa7cf8068 branches on gGameState->mValueD0; 0x212d3e7 resumes and starts 0x3ed3bf9). The keys 0x1654c0x are game mode ids. Re-rated high to medium: mode ids are hashes with unknown sound, and starting a mode needs the unnamed StartMode function. Caveats: mValueD0 offset from the header is not verified; the finding takes it from the source name. Mode ids are hashes whose effect is unknown. A mod can start or stop a mode only by posting these messages or calling StartMode/StopMode (addresses are the nameless functions 00ea9a40/80/c0).
- Data: message keys 0x1654c00 to 0x1654c10 and 0xdbdba1, 0x2ccd1d2, 0x42b4372, 0x36af998, 0x36c4f0a; modes 0x69676f4d, 0xc676ce3e, 0xa8720d1b, 0xd5a6e8bd, 0xa7cf8068, 0xf9fe9926, 0xf90da250, 0x6ed85c78, 0x6973a63d; messages 0x238de9c, 0x22d1adc, 0x212d3e7, 0x248975f, 0x248976a, 0x2489766; gGameState->mValueD0

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Audio::cMixModeManager::Init | 0x00eaa9a0 | 0x00eaa970 | equivalent | src/game/SPAudio/SPAudioMixModeManager.cpp:806 |
| SP::Audio::cMixModeManager::HandleMessage | 0x00ea9dd0 | 0x00ea9da0 | equivalent | src/game/SPAudio/SPAudioMixModeManager.cpp:497 |
| cMixModeManager::StartMode | 0x00ea9a40 | 0x00ea9a10 | exact | src/game/SPAudio/SPAudioMixModeManager.cpp:381 |
| cMixModeManager::StopMode | 0x00ea9a80 | 0x00ea9a50 | exact | src/game/SPAudio/SPAudioMixModeManager.cpp:391 |
| cMixModeManager::IsModeActive | 0x00ea9ac0 | 0x00ea9a90 | exact | src/game/SPAudio/SPAudioMixModeManager.cpp:401 |
| SP::Audio::cMixModeManager::Shutdown | 0x00ea9c70 | 0x00ea9c40 | equivalent | src/game/SPAudio/SPAudioMixModeManager.cpp:442 |

**Mix mode lifecycle and nearest-mode lookup**

- What the game does: cMixMode::Start checks a virtual GetValue (must be 0) and then registers each of its sounds with the manager. Stop and ConfigurePrimitive handle the rest of the lifecycle. IsMixModeInactive tests a virtual flag, and FindNearestMixMode returns the nearest mix mode to a position, filtered by a predicate, over a range of game nouns.
- What a mod could do: Ask which mix mode applies at a position; change a mode's value so it starts or stops; trigger a mode for a region.
- Suggested Luau API: `audio.mixMode.nearest(x, y, z) -> id`.
- Access: call, read-field. Value medium, difficulty medium.
- Trust: Unchecked: the review did not re-read this; it rests on the first pass, which read the source only. Caveats: The source line for FindNearestMixMode is from the batch row (SPAudioMixMode.cpp:624 is inferred from its neighbours). Read from code only.
- Data: virtual slots GetValue at +0x1c and SetValue at +0x34 on the mix mode; sound list vector; position array

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Audio::cMixMode::Start | 0x00ea8f90 | 0x00ea8f80 | equivalent | src/game/SPAudio/SPAudioMixMode.cpp:1001 |
| SP::Audio::cMixMode::Stop | 0x00ea9260 | 0x00ea9250 | exact | src/game/SPAudio/SPAudioMixMode.cpp:1070 |
| SP::Audio::cMixMode::ConfigurePrimitive | 0x00ea9550 | 0x00ea9540 | equivalent | src/game/SPAudio/SPAudioMixMode.cpp:1190 |
| IsMixModeInactive | 0x00ea5420 | 0x00ea5400 | exact | src/game/SPAudio/SPAudioMixMode.cpp:624 |
| FindNearestMixMode | 0x00ea5440 | 0x00ea5420 | exact | src/game/SPAudio/SPAudioMixMode.cpp:631 |

**Mix modes pause and later stop sounds**

- What the game does: cMixModeManager keeps a map of mix modes and a map of sounds. RegisterSound adds a reference to a sound; the first reference pauses the sound's instance. UpdateSounds runs each frame: sounds with no references have their timer advanced, and after 0.5 seconds the sound is stopped and its instance freed, and its effects killed. IsMixableKey recognises keys with a specific type tag. Each mix mode configures three sound vectors from tuning ids 0x6c4692b7, 0x4a253755 and 0xecdc329d.
- What a mod could do: Duck or pause a group of sounds while a scripted mode is active, for example during a cinematic or a menu; read which sounds are held.
- Suggested Luau API: `audio.mixMode.start(id); audio.mixMode.stop(id); audio.mixMode.isActive(id)`.
- Access: call, read-field, write-field, tuning. Value medium, difficulty medium.
- Trust: Name-only: the review judged this from function names, signatures and the first-pass text, and did not open the code. Caveats: Read from source only. StartMode, StopMode and IsModeActive are declared in the header but their bodies are outside this batch, so the mode lifecycle is only partly confirmed.
- Data: Mix mode fields: mModes map, mSounds map, mCurrentContext, mCurrentPauseElements; per-sound SoundNode fields key, instanceId, refCount, fSecsSinceStop; timeout constant 0.5 s; tuning keys 0x6c4692b7, 0x4a253755, 0xecdc329d; mixable key tag 0x497925e; sound-stop message ids 0x347536b, 0x3475385, 0x34753a0.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cMixModeManager::RegisterSound | 0x00ea9b00 | 0x00ea9ad0 | equivalent | src/game/SPAudio/_at_00ea0000.cpp:249 |
| cMixModeManager::UpdateSounds | 0x00ea9880 | 0x00ea9850 | equivalent | src/game/SPAudio/_at_00ea0000.cpp:208 |
| SP::Audio::IsMixableKey | 0x00ea9790 | 0x00ea9780 | exact | src/game/SPAudio/_at_00ea0000.cpp:200 |

**Mix map descriptions bind game values to audio**

- What the game does: cMixEventInlineCommand::Execute reads up to three arguments from a script line: a name (hashed with FNV-1), and optionally two values fetched through a value provider. It builds an AudioMapDescription with gain and field values and adds it to the parser. cMapDescription can be read and written as versioned data (version 1 has two fields, version 2 adds a third).
- What a mod could do: Map a game value (for example a creature's size or a swarm's density) to the gain of a sound mix through a script-level description; save and load these mappings with other mod data.
- Suggested Luau API: `audio.mixMap.bind(name, gainValue, fieldValue); audio.mixMap.save() and load()`.
- Access: call, read-field, write-field. Value low, difficulty hard.
- Trust: Unchecked: the review did not re-read this; it rests on the first pass, which read the source only. Caveats: Read from source only. The value provider and the parser that call this command are outside this batch. Field meanings (gain and field) are named from the struct, not verified in game.
- Data: AudioMapDescription size 0x14; name hash via FNV-1 seed 0x811c9dc5; mix-enable context sets a global property on enable and disable; version field decides whether the third value is read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cMixEventInlineCommand::Execute | 0x00a3cbb0 | 0x00a3cb60 | equivalent | src/game/SPAudio/_at_00a30000.cpp:1098 |
| FUN_00a3cac0 (cMapDescription write) | 0x00a3cac0 | 0x00a3ca70 | exact | src/game/SPAudio/_at_00a30000.cpp:1058 |
| FUN_00a3cb20 (cMapDescription read) | 0x00a3cb20 | 0x00a3cad0 | exact | src/game/SPAudio/_at_00a30000.cpp:1075 |
| MixEnableCtx::Enable | 0x00a3cdf0 | 0x00a3cda0 | exact | src/game/SPAudio/_at_00a30000.cpp:1119 |
| MixEnableCtx::Disable | 0x00a3ce10 | 0x00a3cdc0 | exact | src/game/SPAudio/_at_00a30000.cpp:1127 |

**mixevent definition command**

- What the game does: MixEventAddCommands registers a mixevent command both inline (ArgScript keyword mixevent) and as a block, so audio mix events can be written as script data.
- What a mod could do: Author new mix events in ArgScript data files without touching C++.
- Suggested Luau API: `Data-only: a mix event file with a mixevent block`.
- Access: message, tuning. Value medium, difficulty medium.
- Trust: Unchecked: the review did not re-read this; it rests on the first pass, which read the source only. Caveats: Command arguments accepted are not read here. Read from code only.
- Data: keyword mixevent; block name mixevent; ArgScript command classes MixEventInlineCommand and MixEventCommand

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::MixEventAddCommands | 0x00a3cce0 | 0x00a3cc90 | exact | src/game/SPAudio/SPAudioMixEventDescription.cpp:45 |

**Response curves for sound parameters, set by command**

- What the game does: The audio system keeps a table of curves, each backed by an EAPD object. RegisterCurve creates a curve object; UpdateCurve sets its value and reads three properties (rate in ms, default 70; pitch; volume) to set the curve's rate, pitch and volume. UnregisterCurve removes it. Commands 0x617208b (set value) and 0x3a0fd6e (remove) arrive through the main-thread command path.
- What a mod could do: Drive a parameter such as a sound's volume or pitch from a game value (speed, health, time of day) by setting a curve value from script; remove a curve when a scripted effect ends.
- Suggested Luau API: `audio.curve.set(key, value); audio.curve.clear(key)`.
- Access: call, write-field, event. Value low, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: RegisterCurve/UnregisterCurve read. RegisterCurve inserts into mCurves but UnregisterCurve erases from mSystem.mPlaying, a table mismatch (decompile naming or a real quirk). Command path 0x3a0fcce with sub 0x617208b/0x3a0fd6e confirmed in DoCommandMainThread. Caveats: RegisterCurve uses mCurves while UnregisterCurve uses mSystem.mPlaying; field naming in the decompile may be wrong, so the table is uncertain. Curve key is a hash; async via command queue. Read from source only.
- Data: Curve object class keys 0xb1b104 and 0x61ad433; property ids 0x332c289d (rate, ms, default 70), 0xf61ba344 (pitch), 0xce5935c5 (volume); command keys 0x3a0fcce (curve command group), 0x3475385 (instance key), 0x3a0fce5 (sub-command), 0x39e3c9f (value); sub-commands 0x3a0fd6e (remove) and 0x617208b (update).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cAudioSystem::RegisterCurve | 0x00a44e80 | 0x00a44e50 | equivalent | src/game/SPAudio/SPAudioSystem.cpp:1942 |
| cAudioSystem::UpdateCurve | 0x00a45610 | 0x00a455e0 | equivalent | src/game/SPAudio/SPAudioSystem.cpp:2109 |
| cAudioSystem::UnregisterCurve | 0x00a44f70 | 0x00a44f40 | exact | src/game/SPAudio/SPAudioSystem.cpp:1963 |
| cAudioSystem::InitCurve | 0x00a445a0 | 0x00a44570 | equivalent | src/game/SPAudio/SPAudioSystem.cpp:1782 |
| EapdSystemData::GetCurveValue | 0x00a44290 | 0x00a44260 | equivalent | src/game/SPAudio/SPAudioSystem.cpp:1670 |

**Galaxy, solar and planet context activation and sound update**

- What the game does: GalaxyContextActivate, SolarContextActivate, PlanetContextActivate and their deactivate counterparts set up and tear down each scale. UpdateSound updates the space music and sound state for the current context.
- What a mod could do: Run code when the player enters the galaxy, a solar system or a planet; change the music per context.
- Suggested Luau API: `ribosome.on('context.galaxy', fn); ribosome.on('context.solar', fn); ribosome.on('context.planet', fn)`.
- Access: hook, event. Value medium, difficulty easy.
- Trust: Verified in code: the review read the cited function bodies. Review note: Read UpdateSound and GalaxyContextActivate. UpdateSound reads the solar-system camera zoom (field at +0x68 of a camera controller, header offset) and sends message 0x1959007 with a value from 0 to 1 mixed with the context index (music/ambience parameter). The Activate functions do much more than sound (UI, effects, graphics). Value lowered because app-mode/stage events already exist; these give galaxy/solar/planet scale changes. Caveats: Source only; not run in game. UpdateSound reads a camera field at +0x68 (header offset, unconfirmed). The Activate functions are big and hooking them runs inside space-stage setup; fire a Luau event after the original returns.
- Data: Mode tags 0x303154cc (current mode), 0x74d2735b (system).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSimulatorSpaceGame::GalaxyContextActivate | 0x01003490 | 0x01003330 | exact | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:2298 |
| SP::cSPSimulatorSpaceGame::SolarContextActivate | 0x01003a50 | 0x010038f0 | exact | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:2496 |
| SP::cSPSimulatorSpaceGame::PlanetContextActivate | 0x01003690 | 0x01003530 | exact | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:2373 |
| SP::UpdateSound | 0x010033a0 | 0x01003240 | equivalent | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:2274 |

### Emitters and sounds attached to objects

Emitters are the objects that play sounds for one source in the world. There are three kinds (EAPD patch, sound player, model sound). Each needs a loaded configuration, so attaching an arbitrary sound is not a simple call.

**Emitter sound player: sounds attached to an object (create, start, stop, data)**

- What the game does: EmitterSndPlayer is the object that plays sounds for one source. Create and Init set it up, Start begins playback, SetData loads the sound data, FinalStop ends it, Shutdown releases it. SetProperty and GetProperty read and write the emitter's properties. CreateVoice and DestroyVoice manage the voices it uses. Also: cEmitterSndPlayer::CreateVoice creates a voice for a sound player emitter, and ComputeGainAttenuation computes its gain.
- What a mod could do: Attach a custom sound to any game object that has an emitter (for example a creature's call, a building's hum), or stop one. Create a plain one-shot sound at a position without a patch.
- Suggested Luau API: `ribosome.audio.attachSound(object, soundKey) / emitter:stop()`. The review found the sketch overstates what exists: a mod cannot simply pass a sound key.
- Access: call. Value medium, difficulty hard.
- Trust: Verified in code: the review read the cited function bodies. Review note: Create/Start read; this is the generic EA emitter. Create reads config keys 0x79da6d74, 0x1e4db1eb, 0xed1f36d5, 0x12d2a4d4 (channel mode, curve, listener index, loop). Start needs a loaded config and sound resource, so attaching an arbitrary sound is not a simple call. The finding itself says the game-specific emitters are elsewhere. Re-rated high to medium, medium to hard. Merged with the sound-player emitter voice creation finding. Caveats: Generic EA emitter configured from a resource config (keys above); a mod cannot just pass a sound key. SP-specific emitter types (model sound) are elsewhere. api_sketch attachSound overstates. Read from source only.
- Data: Emitter flags in mFlags; dirty flags 0x30 and 0x40; configuration in mpConfiguration.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::EmitterSndPlayer::Create | 0x00a113c0 | 0x00a11340 | exact | src/game/SPAudio/AudioEmitterSndPlayer.cpp:799 |
| EA::Audio::EmitterSndPlayer::Start | 0x00a114a0 | 0x00a11420 | equivalent | src/game/SPAudio/AudioEmitterSndPlayer.cpp:820 |
| EA::Audio::EmitterSndPlayer::SetData | 0x00a11100 | 0x00a11080 | exact | src/game/SPAudio/AudioEmitterSndPlayer.cpp:685 |
| EA::Audio::EmitterSndPlayer::FinalStop | 0x00a111c0 | 0x00a11140 | exact | src/game/SPAudio/AudioEmitterSndPlayer.cpp:707 |
| EA::Audio::EmitterSndPlayer::Shutdown | 0x00a11380 | 0x00a11300 | exact | src/game/SPAudio/AudioEmitterSndPlayer.cpp:787 |
| EA::Audio::EmitterSndPlayer::SetProperty | 0x00a116f0 | 0x00a11670 | exact | src/game/SPAudio/AudioEmitterSndPlayer.cpp:874 |
| EA::Audio::EmitterSndPlayer::GetProperty | 0x00a11a60 | 0x00a119e0 | exact | src/game/SPAudio/AudioEmitterSndPlayer.cpp:954 |
| EA::Audio::EmitterSndPlayer::CreateVoice | 0x00a13300 | 0x00a13290 | exact | src/game/SPAudio/AudioEmitterSndPlayer.cpp:1582 |
| EA::Audio::EmitterSndPlayer::DestroyVoice | 0x00a124a0 | 0x00a12420 | exact | src/game/SPAudio/AudioEmitterSndPlayer.cpp:1179 |
| SP::Audio::cEmitterSndPlayer::CreateVoice | 0x00a38ea0 | 0x00a38e50 | exact | src/game/SPAudio/SPAudioEmitterSndPlayer.cpp:143 |
| SP::Audio::cEmitterSndPlayer::ComputeGainAttenuation | 0x00a38e40 | 0x00a38df0 | exact | src/game/SPAudio/SPAudioEmitterSndPlayer.cpp:131 |

**EAPd-patch emitter lifecycle and properties**

- What the game does: cEmitterEAPD runs a patch: Start, Stop, Pause and Tick drive it, GetProperty and SetPropertyInternal read and write its properties, and Shutdown releases it.
- What a mod could do: Start, stop or pause a patch-driven sound source; read or set its properties from script.
- Suggested Luau API: `audio.emitter(id).start() / :stop() / :pause() / :set(key, v)`.
- Access: call, write-field. Value medium, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: Start/Stop/Pause read in SPAudioEmitterEAPD.cpp: Start sets property 0x411cb4f7=1.0 and Pause calls the EAPD system with mKey18; matches. Caveats: Property keys not named. Read from code only.
- Data: emitter properties by key

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Audio::cEmitterEAPD::Start | 0x00a377b0 | 0x00a37760 | exact | src/game/SPAudio/SPAudioEmitterEAPD.cpp:146 |
| SP::Audio::cEmitterEAPD::Stop | 0x00a37820 | 0x00a377d0 | exact | src/game/SPAudio/SPAudioEmitterEAPD.cpp:170 |
| SP::Audio::cEmitterEAPD::Pause | 0x00a378e0 | 0x00a37890 | exact | src/game/SPAudio/SPAudioEmitterEAPD.cpp:211 |
| SP::Audio::cEmitterEAPD::GetProperty | 0x00a37930 | 0x00a378e0 | exact | src/game/SPAudio/SPAudioEmitterEAPD.cpp:226 |
| SP::Audio::cEmitterEAPD::SetPropertyInternal | 0x00a379d0 | 0x00a37980 | exact | src/game/SPAudio/SPAudioEmitterEAPD.cpp:248 |
| SP::Audio::cEmitterEAPD::Shutdown | 0x00a37b90 | 0x00a37b40 | exact | src/game/SPAudio/SPAudioEmitterEAPD.cpp:277 |

**Emitter types that play sounds for a model**

- What the game does: There are constructors for three emitter kinds: an EAPD emitter (cEmitterEAPD), a sound-player emitter (cEmitterSndPlayer) and a model sound emitter (ConstructcEmitterModelSound). The sound-player emitter has a resman prefix for resource names. A primitive aggregate decides each frame whether its primitives should update, based on a flag and the child primitives.
- What a mod could do: Find or replace the emitter a creature or building uses; add an emitter to a scripted object.
- Suggested Luau API: `audio.emitter.attach(object, kind); audio.emitter.detach(object)`.
- Access: call, hook. Value low, difficulty hard.
- Trust: Unchecked: the review did not re-read this; it rests on the first pass, which read the source only. Caveats: Read from source only. Where these emitters get created for creatures and buildings is outside this batch.
- Data: Emitter flag offsets (0x27c, 0xe00, 0xe04 on the sound player); emitter id and group id fields.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cEmitterEAPD::cEmitterEAPD | 0x00a37b10 | 0x00a37ac0 | exact | src/game/SPAudio/_at_00a30000.cpp:902 |
| cEmitterSndPlayer::cEmitterSndPlayer | 0x00a38d90 | 0x00a38d40 | exact | src/game/SPAudio/_at_00a30000.cpp:922 |
| ConstructcEmitterSndPlayer | 0x00a420d0 | 0x00a420a0 | exact | src/game/SPAudio/_at_00a40000.cpp:864 |
| ConstructcEmitterEAPD | 0x00a42130 | 0x00a42100 | exact | src/game/SPAudio/_at_00a40000.cpp:870 |
| SP::Audio::`anonymous namespace'::ConstructcEmitterModelSound | 0x00a42190 | 0x00a42160 | exact | src/game/SPAudio/SPAudioSystem.cpp:1126 |
| PrimitiveAggregate::ShouldUpdate | 0x00a36750 | 0x00a36700 | exact | src/game/SPAudio/_at_00a30000.cpp:884 |

**Model-sound emitter driven by three tuning floats**

- What the game does: cEmitterModelSound::ReadTuningValues loads four floats (keys 0x5b1939b1, 0x2c4f23d4, 0x5b1939b2, 0x2c4f23d7) into lerp targets. SetProperty writes three values (keys 0x25df0108, 0x26341ede, 0x71bc3009). Tick feeds the input value through response curves into two lerped gain values and combines them with scale values to set outputs. ComputeGainAttenuation returns a constant 1.0, so this emitter type does not apply distance attenuation in code.
- What a mod could do: Change how a model-driven sound fades or pitches with a parameter; replace the response curves; force a constant gain.
- Suggested Luau API: `audio.emitter(id).setParam('drive', v) ; audio.emitter(id).setCurve(...)`.
- Access: tuning, write-field, hook. Value medium, difficulty medium.
- Trust: Name-only: the review judged this from function names, signatures and the first-pass text, and did not open the code. Caveats: Which float means volume and which means pitch is inferred from names. Attenuation returning 1.0 is what the code does; whether the game relies on it elsewhere is not checked. Read from code only.
- Data: tuning keys 0x5b1939b1, 0x2c4f23d4, 0x5b1939b2, 0x2c4f23d7; property keys 0x25df0108 (the same key the preferences use for gain), 0x26341ede (input), 0x71bc3009; EmTuning fields f3c to f54

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Audio::cEmitterModelSound::ReadTuningValues | 0x00a383f0 | 0x00a383a0 | exact | src/game/SPAudio/SPAudioEmitterModelSound.cpp:481 |
| SP::Audio::cEmitterModelSound::SetProperty | 0x00a38310 | 0x00a382c0 | exact | src/game/SPAudio/SPAudioEmitterModelSound.cpp:449 |
| SP::Audio::cEmitterModelSound::Tick | 0x00a384d0 | 0x00a38480 | equivalent | src/game/SPAudio/SPAudioEmitterModelSound.cpp:513 |
| SP::Audio::cEmitterModelSound::ComputeGainAttenuation | 0x00a37b70 | 0x00a37b20 | exact | src/game/SPAudio/SPAudioEmitterModelSound.cpp:264 |
| SP::Audio::cEmitterModelSound::CreateEmitter | 0x00a38900 | 0x00a388b0 | exact | src/game/SPAudio/SPAudioEmitterModelSound.cpp:544 |
| SP::Audio::cEmitterModelSound::SetConfiguration | 0x00a382c0 | 0x00a38270 | exact | src/game/SPAudio/SPAudioEmitterModelSound.cpp:431 |

**Placeable sound volume, pitch, position and commit**

- What the game does: cPlaceableSound::SetVolume stores the volume and sends it to the audio event if one is active. SetPitch stores the pitch and sends it. CommitAllProperties reads the listener gain values (0x1e0 and 0x1e4) and sends the volume, pitch and gain events to the audio system with a handle, then sets two audio flags. Update and SetPosition handle the spatial part, and Write saves the sound.
- What a mod could do: Change a placed sound's volume or pitch from script, or add a sound that follows a position.
- Suggested Luau API: `game.audio.placeSound(pos, asset){volume=..., pitch=...}`. The sketch is invented; the review did not establish where placeable sounds appear in the game.
- Access: write-field, call, event. Value medium, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: Read CommitAllProperties, SetVolume, SetPitch. Behavior matches, but the member names (m64, mE0, m114...) are guessed offsets: SetVolume tests mE0 for the audio event handle while SetPitch/CommitAllProperties use m114, so 'if one is active' refers to different fields. The API sketch was invented; what a cPlaceableSound is used for in the game (editor/world placed ambient sounds) was not shown, so value lowered. Caveats: Audio event ids are not named. SetVolume checks field +0xE0 for the event handle but SetPitch checks +0x114 (offsets from the decompile, not confirmed, likely header/layout mistakes or two different handles). Threading with the audio system not checked. Where placeable sounds appear in the game was not established.
- Data: Audio event ids 0xc57f4567 (volume), 0x25df0108 (pitch), 0x12d2a4d4, 0x66ef9aba, 0xe4dd1818, 0x0cd928a9, 0x71bc3009; audio system AT, handle at +0x114

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cPlaceableSound::SetVolume | 0x00eaba90 | 0x00eaba60 | exact | src/game/SPGonzago/_at_00ea0000.cpp:663 |
| cPlaceableSound::SetPitch | 0x00eabb10 | 0x00eabae0 | exact | src/game/SPGonzago/_at_00ea0000.cpp:676 |
| cPlaceableSound::CommitAllProperties | 0x00eab900 | 0x00eab8d0 | exact | src/game/SPGonzago/_at_00ea0000.cpp:630 |
| cPlaceableSound::Update | 0x00eabf30 | 0x00eabf00 | exact | src/game/SPGonzago/_at_00ea0000.cpp:802 |
| cPlaceableSound::SetPosition | 0x00eac310 | 0x00eac2e0 | exact | src/game/SPGonzago/_at_00ea0000.cpp:906 |

**Editor sound symbols and block sound updates**

- What the game does: SetSoundSymbol sends an audio-system message (0x347537a) that sets an object ID (0x3475385), a symbol ID (0x34753a7) and a string value (0x34753b0). UpdateModelSounds, in play mode, takes the sound of the block with the highest value (cost divided by scale range, times a scale property 0x46d0572), and plays its sound object (property 0x46d0560). SetSoundBlockAdded and SetSoundBlockRemoved update the sound list when blocks change. PostSoundMessage sends a plain object/value message.
- What a mod could do: Override the sound a creature makes; attach sounds to parts from a mod; read which part sound is active.
- Suggested Luau API: `game.audio.setSymbol(objectId, symbolId, value); ribosome.on('editor.sound_changed', fn)`.
- Access: ['call', 'message', 'read-field']. Value low, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: Read PostSoundMessage, SetSoundSymbol and UpdateModelSounds. Matches: in play mode the editor picks the block with highest cost/scale-range*scale-property that has a sound, and starts it by name at 0,0,0 via Start3dSoundByName (and stops with message 0x347536b). Editor-only. Caveats: Read from source only; not tried in the game. Symbol names are hashes; their meaning in the audio system is not confirmed.
- Data: Audio messages 0x347537a, 0x3475385, 0x34753a7, 0x34753b0; properties 0x46d0560 (sound), 0x46d0572 (scale).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SetSoundSymbol | 0x00572070 | 0x00572070 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:8164 |
| PostSoundMessage | 0x00572020 | 0x00572020 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:8152 |
| SP::cAppModeEditorBase::UpdateModelSounds | 0x00574f30 | 0x00574f30 | equivalent | src/game/SPEditors/SPAppModeEditorBase.cpp:9302 |
| SP::cAppModeEditorBase::SetSoundBlockAdded | 0x00577130 | 0x00577130 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:9805 |
| SP::cAppModeEditorBase::SetSoundBlockRemoved | 0x005771f0 | 0x005771f0 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:9829 |

### Message bus between patches and the game

Audio patches (EAPD) can post a game message, and game code can address patch objects by name. This is the route for a script to react to audio events and to send values into audio logic.

**Audio patches send events to the game (sendgame)**

- What the game does: The sendgame object lets an EAPD audio patch post a game message. sendgame_anything wraps its inputs into an EAPD command of type 0x40fdf2f with a payload of type 0x40fdfd9; the command is parsed in the main thread by cEapdMessage::Init, and when it matches, the game posts message 0x41638ca with the payload. Also: SendGame::Register registers the sendgame Eapd class, which carries messages from patches back toward the game. SP_Audio_Mixer_Register registers the mixer class with a use method.
- What a mod could do: React to audio-side events from a mod: a patch that reaches a musical point or a beat can notify the Luau script through the game message server. Receive a message that an audio patch sends to the game; register a new bridge object.
- Suggested Luau API: `ribosome.on('audio.patchEvent', fn(name, value))`.
- Access: message, event. Value medium, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: DoCommandMainThread case 0x40fdf2f builds a cEapdMessage and sends message 0x41638ca via the EA message server: confirmed. The same id 0x41638ca is also posted by creature behavior trees and handled by city music, so listeners must check the payload. Merged with the sendgame/mixer class finding. Re-rated high to medium. Caveats: Message 0x41638ca is shared with other systems (creature behavior trees, city music), so a listener must filter by the cEapdMessage payload. Which shipped patches contain a sendgame object is unknown. Timing crosses the audio thread command queue.
- Data: Command types 0x40fdf2f (eapd message) and 0x40fdfd9 (payload); command-building ids 0x40fdfd9, 0x40fe010 (symbol), 0x40fdffb (float); posted message 0x41638ca; patch object name symbols.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| sendgame_new | 0x00a3eef0 | 0x00a3eea0 | exact | src/game/SPAudio/_at_00a30000.cpp:1328 |
| sendgame_anything | 0x00a3ef30 | 0x00a3eee0 | exact | src/game/SPAudio/_at_00a30000.cpp:1342 |
| cEapdMessage::Init | 0x00a34dc0 | 0x00a34d70 | equivalent | src/game/SPAudio/_at_00a30000.cpp:839 |
| cAudioSystem::DoCommandMainThread (eapd message branch) | 0x00a45780 | 0x00a45750 | equivalent | src/game/SPAudio/SPAudioSystem.cpp:2153 |
| SP::Audio::SendGame::Register | 0x00a3f000 | 0x00a3efb0 | exact | src/game/SPAudio/SpAudioObjectSendGame.cpp:40 |
| SP::Audio::Mixer::Register | 0x00a3d380 | 0x00a3d330 | exact | src/game/SPAudio/SPAudioObjectMixer.cpp:55 |
| EA::Audio::Eapd::class_addsymbol | 0x00a47f50 | 0x00a47f20 | exact | src/game/SPAudio/SmallFunctions3.cpp:26 |

**Named symbol and message bus for audio objects**

- What the game does: SymbolManager binds symbols to objects, finds them by name or hash (Find, GetSymbolFromName), and delivers floats or messages to bound objects (SendFloat, SendMessage). This is how game code and patches address each other.
- What a mod could do: Send a float or message to a named audio object (for example a sendgame or mixer object) from script; look up whether a named audio object exists.
- Suggested Luau API: `audio.send('name', 1.0) ; audio.bind(name) ; audio.hasSymbol(name)`.
- Access: call, message. Value medium, difficulty medium.
- Trust: Unchecked: the review did not re-read this; it rests on the first pass, which read the source only. Caveats: Dispatch order and threading not traced. Symbol names used by the retail game are not all known. Read from code only.
- Data: symbols are a 64-bit hash plus name pointer (t_symbol); EapdHashString hashes names

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::Eapd::SymbolManager::Find | 0x00a66ec0 | 0x00a66e70 | exact | src/game/SPAudio/eapdsymbolmanager.cpp:1290 |
| EA::Audio::Eapd::SymbolManager::SendFloat | 0x00a66fd0 | 0x00a66f80 | exact | src/game/SPAudio/eapdsymbolmanager.cpp:1346 |
| EA::Audio::Eapd::SymbolManager::SendMessage | 0x00a67130 | 0x00a670e0 | exact | src/game/SPAudio/eapdsymbolmanager.cpp:1404 |
| EA::Audio::Eapd::SymbolManager::GetSymbolFromName | 0x00a67570 | 0x00a67520 | equivalent | src/game/SPAudio/eapdsymbolmanager.cpp:1593 |
| SymbolManager::ClearClasses | 0x00a66d60 | 0x00a66d10 | equivalent | src/game/SPAudio/eapdsymbolmanager.cpp:1230 |

**Packed audio command queue and typed parameter accessors**

- What the game does: Commands are written as a three-word header (id, size, type) followed by a 4-byte-aligned payload. The reader (BeginRead, ReadNext, FinishCommand, CancelCommand) walks the queue, EnumParameter and Find locate a parameter by id, and the Get/Set accessors read or write typed values: float, bool, uint32, uint64, string8, void pointer, data, Vector3 and Matrix33. The type codes are float 0, uint32 1, string8 3, voidptr 4, data 5, Vector3 6, Matrix33 7.
- What a mod could do: Build audio commands from a mod (play a sound, set a parameter) by writing the same packed layout, or read the queue to log what the game requests.
- Suggested Luau API: `ribosome.audio.command({id = ..., params = {...}})`.
- Access: message. Value medium, difficulty hard.
- Trust: Name-only: the review judged this from function names, signatures and the first-pass text, and did not open the code. Caveats: Read from source only, not tried in game. The queue has one writer and one reader thread; a mod writer needs the right side of that rule. Command ids are hashed and their meanings are not listed here.
- Data: Header is 12 bytes (id, size, type); payload is padded to 4 bytes; type codes listed above.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::CmdQueue::FinishCommand | 0x00a0f940 | 0x00a0f8c0 | exact | src/game/SPAudio/AudioCommandQueue.cpp:128 |
| EA::Audio::CmdQueue::CancelCommand | 0x00a0f960 | 0x00a0f8e0 | exact | src/game/SPAudio/AudioCommandQueue.cpp:139 |
| EA::Audio::CmdQueue::ReadNext | 0x00a0f9a0 | 0x00a0f920 | exact | src/game/SPAudio/AudioCommandQueue.cpp:150 |
| EA::Audio::CmdQueue::BeginRead | 0x00a0f9f0 | 0x00a0f970 | exact | src/game/SPAudio/AudioCommandQueue.cpp:167 |
| EA::Audio::Command::EnumParameter | 0x00a0f880 | 0x00a0f800 | exact | src/game/SPAudio/AudioCommandQueue.cpp:89 |
| EA::Audio::Command::Find | 0x00a0f8e0 | 0x00a0f860 | exact | src/game/SPAudio/AudioCommandQueue.cpp:106 |
| EA::Audio::Command::GetString8 | 0x00a0faf0 | 0x00a0fa70 | exact | src/game/SPAudio/AudioCommandQueue.cpp:208 |
| EA::Audio::Command::GetVector3 | 0x00a0fc10 | 0x00a0fb90 | exact | src/game/SPAudio/AudioCommandQueue.cpp:260 |
| EA::Audio::Command::SetFloat | 0x00a0fd30 | 0x00a0fcb0 | exact | src/game/SPAudio/AudioCommandQueue.cpp:300 |
| EA::Audio::Command::DeleteParameter | 0x00a0fd70 | 0x00a0fcf0 | exact | src/game/SPAudio/AudioCommandQueue.cpp:312 |

**Foot-type primitive parameters**

- What the game does: The foot-type primitive reads four float parameters (keys 0x39fa0be, 0x39fa0c4, 0x39fa0ca, 0x39fa0cf) from the sound command and uses them to pick the footstep variant. ReadTuningValues for the base type loads its tuning from the audio configuration.
- What a mod could do: Tune footstep selection from creature speed or weight by changing the values passed in the sound command.
- Suggested Luau API: `audio.setSoundParam(cmd, 'foot_weight', 0.8)`.
- Access: tuning, write-field. Value medium, difficulty medium.
- Trust: Unchecked: the review did not re-read this; it rests on the first pass, which read the source only. Caveats: Meaning of each of the four floats is not established from names alone. Only parts of the foot-type file were read. Read from code only.
- Data: float keys 0x39fa0be, 0x39fa0c4, 0x39fa0ca, 0x39fa0cf; tuning key fields mKeyInstance, mKeyType, mKeyGroup

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Audio::cEventModifierPrimitiveFootTypeBase::ReadTuningValues | 0x00a3af80 | 0x00a3af30 | equivalent | src/game/SPAudio/SPAudioEventModifierPrimitiveFootType.cpp:496 |
| SP::Audio::cEventModifierPrimitive::ReadTuningValues | 0x00a3a610 | 0x00a3a5c0 | exact | src/game/SPAudio/SPAudioEventModifierPrimitive.cpp:195 |
| FootType function that reads the four floats (unnamed in batch, lines 430 to 471) | 0x00a3ac40 | 0x00a3abf0 | exact | src/game/SPAudio/SPAudioEventModifierPrimitiveFootType.cpp:430 |

**Event name modifiers: footstep surface suffix, mouth/voice names, modifier mask rules**

- What the game does: LoadEventModifiersMap reads an audio configuration, takes every key whose type is 0x13 (a string list), lowercases each string and ORs a bit per name: foottype 2, epicfoottype 4, mouthtype 8, surfacetype 0x10, alias 0x20. ModifyEvent then applies the modifier primitives whose bits match. AddPrimitive fills one of six slots.
- What a mod could do: Turn on or off footstep, mouth or surface modifiers per creature or event through configuration data; add a new modifier type name.
- Suggested Luau API: `hook ModifyEvent (0x00a3b9a0) and rewrite the suffix, or supply a new suffix table in native code`.
- Access: tuning, call. Value medium, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: Read the surface-type ModifyEvent in full; the suffix table is as stated (3 grass, 1 wade, 2 splash, 4 ice, 5 lava, hashes sand/wood/rock/glass/metal, default dirt). LoadEventModifiersMap mask values not reread. Mouth type (finding 23) judged from names/summary only. Merged the three event-name modifier findings. Caveats: Surface-type values come from the sound command (key 0x39fa376) and were not checked against terrain data. The suffix only renames the event; a sound with that name must exist. Mouth-type behaviour (keys 0x39fb001, 0x39f9...) not verified in code. Config asset name not confirmed.
- Data: modifier config instance id gEventModifiersKey; type 0x13 string-list properties; bits 2, 4, 8, 0x10, 0x20; up to six primitive slots

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Audio::cEventModifier::LoadEventModifiersMap | 0x00a39ce0 | 0x00a39cf0 | equivalent | src/game/SPAudio/SPAudioEventModifier.cpp:970 |
| SP::Audio::cEventModifier::ConvertStringToMaskBit | 0x00a390d0 | 0x00a39080 | exact | src/game/SPAudio/SPAudioEventModifier.cpp:729 |
| SP::Audio::cEventModifier::ModifyEvent | 0x00a39350 | 0x00a39300 | equivalent | src/game/SPAudio/SPAudioEventModifier.cpp:797 |
| cEventModifier::AddPrimitive | 0x00a39280 | 0x00a39230 | exact | src/game/SPAudio/SPAudioEventModifier.cpp:749 |
| cEventModifier::RemovePrimitive | 0x00a392d0 | 0x00a39280 | exact | src/game/SPAudio/SPAudioEventModifier.cpp:768 |
| SP::Audio::cEventModifier::Init | 0x00a3a180 | 0x00a3a190 | exact | match/slices/s00a39ce0/s00a39ce0.cpp |
| SP::Audio::cEventModifierPrimitiveSurfaceType::ModifyEvent | 0x00a3b9a0 | 0x00a3b950 | exact | src/game/SPAudio/SPAudioEventModifierPrimitiveSurfaceType.cpp:77 |
| SP::Audio::cEventModifierPrimitive::Append | 0x00a3a4c0 | 0x00a3a4d0 | exact | src/game/SPAudio/SPAudioEventModifierPrimitive.cpp:182 |
| SP::Audio::cEventModifierPrimitiveMouthType::ModifyEvent | 0x00a3b3a0 | 0x00a3b350 | equivalent | src/game/SPAudio/SPAudioEventModifierPrimitiveMouthType.cpp:172 |
| SP::Audio::cEventModifierPrimitiveMouthType::cEventModifierPrimitiveMouthType | 0x00a3a070 | 0x00a3a080 | exact | src/game/SPAudio/SPAudioEventModifier.cpp:1025 |

**Per-sound configuration keys and the audio property bags**

- What the game does: ConfigureSound reads each sound's settings from its configuration: sound type (0x51997db2), priority mode (0xd9ec19d6), looping (0xfd9003a3), duration (0xb1f42539, which sets flag 0x400), low-gain exempt (0xd1daef42, flag 0x1000), pre-fade (0x6257eb2a), and loop-playlist (0x3c10c7b9). It then creates the primitive bindings for the sound's parameters (gain, pitch, distance and so on).
- What a mod could do: Read a sound's type, duration or looping flag to decide what the game is playing; change looping or pre-fade for a sound by overriding its configuration before it starts.
- Suggested Luau API: `audio.soundInfo(id) -> {type, duration, looping} (read-only)`.
- Access: read-field. Value medium, difficulty medium.
- Trust: Verified in code: the review read the cited function bodies. Review note: Read ConfigureSound region (AudioSound.cpp:2173 ConfigureNoteImpl, 2628) and TryStartSound. Config keys listed (0x51997db2 type, 0xd9ec19d6 priority/mode) appear in TryStartSound and the sound code. Merged with the generic property-bag finding (ResourceConfiguration typed getters), which is the means of reading these keys. Value lowered: sounds are defined in game data, so a modder would edit packages, not call this. Caveats: Read from source only. Primitive keys not mapped to parameter names. TryStartSound also reads 0x12d2a4d4 (limit by distance), 0x6dd08218, 0xf616b72/0x3593710 (min/max distance), 0x393f7f7d (volume), 0xbaf7f4f9, 0x701ed91e. ResourceConfiguration is a generic hashed typed property list; hooking its getters would let a mod override per-sound settings but with many callers.
- Data: Keys: 0x51997db2 type, 0xd9ec19d6 priority mode, 0xfd9003a3 looping, 0xb1f42539 duration, 0xd1daef42 exempt, 0x6257eb2a pre-fade, 0x3c10c7b9 loop playlist; primitive keys 0x2406a047, 0x25df0108, 0x0f616b72, 0x03593710, 0x29e8b9f8, 0x8fc9308e, 0x56e7c242, 0x71bc3009, 0x98ac8996, 0xe8ab99b9, 0x393f7f7d.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::Sound::ConfigureSound | 0x00a20060 | 0x00a1ffe0 | equivalent | src/game/SPAudio/AudioSound.cpp:2628 |
| EA::Audio::Sound::ConfigureNote | 0x00a1eb50 | 0x00a1ead0 | exact | src/game/SPAudio/AudioSound.cpp:2173 |
| EA::Audio::ResourceConfiguration::GetProperty | 0x00a18620 | 0x00a185a0 | exact | src/game/SPAudio/AudioResourceConfiguration.cpp:948 |
| EA::Audio::ResourceConfiguration::GetPropertyIDs | 0x00a18760 | 0x00a186e0 | exact | src/game/SPAudio/AudioResourceConfiguration.cpp:1004 |
| EA::Audio::ResourceConfiguration::HasProperty | 0x00a187f0 | 0x00a18770 | exact | src/game/SPAudio/AudioResourceConfiguration.cpp:1028 |
| EA::Audio::ResourceConfiguration::SetProperty | 0x00a19600 | 0x00a19580 | equivalent | src/game/SPAudio/AudioResourceConfiguration.cpp:1239 |
| EA::Audio::ResourceConfiguration::Read | 0x00a19e90 | 0x00a19e10 | equivalent | src/game/SPAudio/AudioResourceConfiguration.cpp:1421 |
| EA::Audio::FactoryConfiguration::WriteResource | 0x00a17da0 | 0x00a17d20 | equivalent | src/game/SPAudio/AudioResourceConfiguration.cpp:683 |
| EA::Audio::FactoryConfiguration::CreateResource | 0x00a17c70 | 0x00a17bf0 | exact | src/game/SPAudio/AudioResourceConfiguration.cpp:628 |
| EA::Audio::ResourceConfiguration::UpdateAggregatedProperties | 0x00a18910 | 0x00a18890 | complete-not-exact | src/game/SPAudio/AudioResourceConfiguration.cpp:1079 |
| EA::Audio::ResourceConfiguration::GetPropertyAsKey | 0x00a174d0 | 0x00a17450 | exact | src/game/SPAudio/AudioResourceConfiguration.cpp:371 |
| EA::Audio::ResourceConfiguration::GetPropertyAsFloat | 0x00a177b0 | 0x00a17730 | exact | src/game/SPAudio/AudioResourceConfiguration.cpp:493 |

### EAPD patch runtime and assets

EAPD is a Pure Data style patch runtime embedded in the audio engine. Shipped patches are game data, and the review found no way shown to author or load patches from a mod. These entries are kept for completeness and rated low.

**Chorus and multi-tap delay effect processors**

- What the game does: Chorus::Process runs a multi-voice chorus (up to a per-voice delay and feedback set, scanned in groups of four) and computes a decay tail from the largest feedback. MultiDelay::Process runs a multi-tap delay with feedback. Also: The batch includes the constructors and destructor view for a chorus effect built from six delay lines. The delay line type initialises its own buffer fields. A plugin with a delay buffer uses the rw audio allocator in another file.
- What a mod could do: Add a chorus or delay to a sound class by configuring a new effect voice count, delay and feedback values; or write a custom effect that follows the same processing shape. Not a practical mod surface; a custom effect would need the plugin registry.
- Suggested Luau API: `ribosome.audio.addEffect('chorus', {voices = 4, delay = 0.02})`.
- Access: write-field. Value low, difficulty hard.
- Trust: Unchecked: the review did not re-read this; it rests on the first pass, which read the source only. Caveats: Read from source only, not tried in game. The effect code runs on the audio thread with no game-side safety. Parameter units are not confirmed.
- Data: Chorus voice array with per-voice delay and feedback fields; MultiDelay voices.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| rw::audio::core::Chorus::Process | 0x00a14a60 | 0x00a149f0 | equivalent | src/game/SPAudio/AudioPluginChorus.cpp:148 |
| rw::audio::core::MultiDelay::Process | 0x00a15220 | 0x00a15160 | equivalent | src/game/SPAudio/AudioPluginDelay.cpp:156 |
| Chorus::Chorus | 0x00a149b0 | 0x00a14940 | exact | src/game/SPAudio/_at_00a10000.cpp:724 |
| tDelayLine::tDelayLine | 0x00a14980 | 0x00a14910 | exact | src/game/SPAudio/_at_00a10000.cpp:714 |
| ChorusDtorView::~ChorusDtorView | 0x00a14a10 | 0x00a149a0 | exact | src/game/SPAudio/_at_00a10000.cpp:736 |

**Instance management: flush and group lookup**

- What the game does: InstanceManager::FlushAll walks all live patch instances and flushes them. Instance::GetGroup finds a group by symbol in an instance.
- What a mod could do: Stop and clear every patch sound at once, for example on a level or stage change.
- Suggested Luau API: `audio.flushAll()`.
- Access: call. Value low, difficulty easy.
- Trust: Unchecked: the review did not re-read this; it rests on the first pass, which read the source only. Caveats: Flush side effects not traced. Read from code only.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::Eapd::InstanceManager::FlushAll | 0x00a65fe0 | 0x00a65f90 | equivalent | src/game/SPAudio/eapdinstancemanager.cpp:107 |
| EA::Audio::Eapd::InstanceManager::Init | 0x00a65f90 | 0x00a65f40 | exact | src/game/SPAudio/eapdinstancemanager.cpp:99 |
| EA::Audio::Eapd::Instance::GetGroup | 0x00a64cb0 | 0x00a64c90 | exact | src/game/SPAudio/eapdinstance.cpp:1101 |
| EA::Audio::Eapd::GetGroupSymbol | 0x00a635d0 | 0x00a63610 | equivalent | src/game/SPAudio/eapdinstance.cpp:802 |
| SP::Audio::cEAPDVoiceManager::UnregisterInstanceGroup | 0x00a46150 | 0x00a46120 | exact | src/game/SPAudio/MoreSmallFunctions.cpp:99 |

**Play object starts named sounds in an instance**

- What the game does: Play::Start looks up the group by name in the instance; if the group is missing it resolves the dollar-argument symbol and starts from the name hash. StartSelect and play_startselect choose a group index and a start time.
- What a mod could do: Trigger a named patch sound at a time offset, or select one of a group's variants.
- Suggested Luau API: `audio.patch(instance):play(name, time)`.
- Access: call. Value low, difficulty medium.
- Trust: Unchecked: the review did not re-read this; it rests on the first pass, which read the source only. Caveats: Voice stealing and step rules not traced. Read from code only.
- Data: Play fields mName (hash and name), mInstance, mbSteal, mnStepRule, mnMaxVoices; sPlayLocation

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::Eapd::Play::Start | 0x00a540f0 | 0x00a54150 | exact | src/game/SPAudio/eapdplay.cpp:819 |
| EA::Audio::Eapd::Play::StartSelect | 0x00a54200 | 0x00a54260 | exact | src/game/SPAudio/eapdplay.cpp:858 |
| EA::Audio::Eapd::play_start | 0x00a54520 | 0x00a54580 | exact | src/game/SPAudio/eapdplay.cpp:956 |
| EA::Audio::Eapd::play_startselect | 0x00a54560 | 0x00a545c0 | exact | src/game/SPAudio/eapdplay.cpp:968 |

**Load EAPD patch and asset data**

- What the game does: EapdAssetManager::Load checks a header (magic word, kind 1, 2 or 3, version 2, nonzero field count) and then parses symbols and records from the rest of the data. Assets can be released by key, and freed in bulk.
- What a mod could do: Ship new patch or sound-logic assets in a mod package; validate a file before the game uses it.
- Suggested Luau API: `audio.asset.validate(bytes) returns bool; audio.asset.load(path)`.
- Access: call. Value low, difficulty hard.
- Trust: Unchecked: the review did not re-read this; it rests on the first pass, which read the source only. Caveats: Read from source only. The header layout is read from the code, not checked against real asset files. The magic value is a global not visible in this batch.
- Data: Asset magic word (gAssetMagic), header kinds 1, 2, 3, header version 2, header field count at offset 16; symbol hashing with EapdHashString.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EapdAssetManager::Load | 0x00a63dd0 | 0x00a63e10 | equivalent | src/game/SPAudio/_at_00a60000.cpp:1824 |
| EapdAssetManager::FreeAll | 0x00a64560 | 0x00a64570 | equivalent | src/game/SPAudio/_at_00a60000.cpp:2022 |
| EapdAssetManager::ReleaseNodeAt34 | 0x00a642f0 | 0x00a64330 | exact | src/game/SPAudio/_at_00a60000.cpp:1905 |
| EapdAssetsT<ListTableA>::Init | 0x00a65db0 | 0x00a65d60 | exact | match/slices/s00a58950/s00a58950.cpp |
| EapdHashString | 0x00a66970 | 0x00a66920 | exact | src/game/SPAudio/_at_00a60000.cpp:2361 |

**Pause a patch canvas and send values to all instances**

- What the game does: PauseCanvas pauses a patch canvas with a float value. SendFloatToAll and SendSymbolToAll walk every instance of a patch and send a float or symbol to its outlets. SendSymbolList sends a bang to each outlet. busy_float forwards a float to an instance parameter sink, and XThisInstance::StoreFlag stores an instance flag and sets the symbols used by the current event.
- What a mod could do: Pause or resume a running patch from script; broadcast a float or symbol to every instance of an audio patch, such as a global intensity value.
- Suggested Luau API: `audio.patch.pause(name, flag); audio.patch.broadcast(name, value)`.
- Access: call, write-field. Value low, difficulty medium.
- Trust: Unchecked: the review did not re-read this; it rests on the first pass, which read the source only. Caveats: Read from source only. Recursion depth is capped at 1000 in these walks; that guard is visible in the code.
- Data: Patch instance outlets walked from the canvas list; symbols --current--, grp, snr, sns used for the current event.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::Eapd::PauseCanvas | 0x00a64a10 | 0x00a64a00 | exact | src/game/SPAudio/_at_00a60000.cpp:2200 |
| EA::Audio::Eapd::SendFloatToAll | 0x00a647b0 | 0x00a647c0 | exact | src/game/SPAudio/_at_00a60000.cpp:2124 |
| EA::Audio::Eapd::SendSymbolToAll | 0x00a64820 | 0x00a64830 | exact | src/game/SPAudio/_at_00a60000.cpp:2149 |
| EA::Audio::Eapd::busy_float | 0x00a63310 | 0x00a63350 | exact | src/game/SPAudio/_at_00a60000.cpp:1361 |
| XThisInstance::StoreFlag | 0x00a633e0 | 0x00a63420 | exact | src/game/SPAudio/_at_00a60000.cpp:1369 |

**EAPD patch runtime and its object library**

- What the game does: The audio engine embeds a Pure Data style patch runtime called EAPD. It has a class registry, outlets and inlets, canvases, a scheduler with clock ticks, and object families: arithmetic (add, sub, mul, div, pow, max, min), comparisons and bit operations, math (sin, cos, tan, atan, sqrt, log, exp, abs, clip), tables, menus, fx arrays, collections, print, makenote, random, mtof and sliders. Patches are data assets with a magic header.
- What a mod could do: Author new audio behaviour as patches (sound logic written as graphs of objects) and load them alongside sound assets; print objects can write to the audio log for debugging.
- Suggested Luau API: `audio.patch.load(name); audio.patch.pause(name); audio.patch.send(name, inlet, value)`.
- Access: call, hook. Value low, difficulty hard.
- Trust: Name-only: the review judged this from function names, signatures and the first-pass text, and did not open the code. Review note: Checked that conf_init runs the object init chains (mess_init, obj_init, graphics/control objects). The rest judged from names. Value lowered from high: no way to load or author patches from a mod was shown, and patches are baked game data. Caveats: Read from source only. This is a large runtime; the batch covers only part of the object library, and the patch file format and loader are in other batches. The debug-only canvas drawing code is present but its use in the shipped game is not confirmed.
- Data: Object family names are symbols such as add, sub, mul, div, pow, max, min, print, random, makenote, mtof, table, menu, coll, trixie, sendgame; class registration through class_new and class_addmethod.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::Eapd::conf_init | 0x00a495e0 | 0x00a495b0 | exact | src/game/SPAudio/_at_00a40000.cpp:1001 |
| EA::Audio::Eapd::clock_setftime | 0x00a492c0 | 0x00a49290 | exact | src/game/SPAudio/_at_00a40000.cpp:965 |
| EA::Audio::Eapd::sched_tick | 0x00a492e0 | 0x00a492b0 | equivalent | src/game/SPAudio/_at_00a40000.cpp:974 |
| EA::Audio::Eapd::add_bang (arithmetic family) | 0x00a54890 | 0x00a548f0 | exact | match/slices/s00a53f90/s00a53f90.cpp |
| EA::Audio::Eapd::getEq (comparison family) | 0x00a550e0 | 0x00a55140 | exact | match/slices/s00a550e0/s00a550e0.cpp |
| EA::Audio::Eapd::atan_new | 0x00a56460 | 0x00a564c0 | exact | match/slices/s00a56460/s00a56460.cpp |
| EA::Audio::Eapd::print_anything | 0x00a5ebb0 | 0x00a5ebf0 | exact | match/slices/s00a5e0f0/s00a5e0f0.cpp |
| EA::Audio::Eapd::random_uniform | 0x00a5ec90 | 0x00a5ecd0 | exact | match/slices/s00a5e0f0/s00a5e0f0.cpp |
| makenote_new | 0x00a5da60 | - | exact | match/slices/s00a5d3c0/s00a5d3c0.cpp |
| EA::Audio::Eapd::mtof | 0x00a52020 | 0x00a51ff0 | exact | match/slices/s00a510e0/s00a510e0.cpp |

### Not useful for mods

- Eapd class registry and symbols: Class registry of EAPD objects; internal, no modder-visible use and hard.
- Hidden patch editor and file dialogs in the audio build: Patch editor/file dialogs compiled into the audio build but not reachable in retail; no use.
- Note and polyphony objects: EAPD patch objects (makenote, poly, bag) are inside shipped audio patches; scripts cannot reach them.
- Tables and table I/O objects: EAPD table objects; patch internal.
- Time-based patch objects (metro, line, timer, pipe, delay): EAPD time objects (metro, line, timer); patch internal.
- Voice start time and logical clock: Voice start time and logical clock; no use for a script.
- NPC city music manager and per-NPC music handles: Vague: most methods unnamed, nothing concrete to hook.
- Ambience cheat command: Keyword and action not confirmed; debug cheat with nothing usable.
- Ambience layer names: Names of ambience layers; trivial and subsumed by the ambience layer finding.
- Patch-editor debug overlay and canvas queries: Patch-editor debug overlay; not reachable.
- Verbose audio logging, debug error object, and UDP telemetry: Debug logging and UDP telemetry; not useful for mods.
- Unused or partly used audio paths: Unused or partly used audio paths; nothing a modder can use.
- Mixer command path and block mixing: Mixer command path and block mixing; DSP internals, hard, no modder use.
- Aggregate several parameter sources into one value (min, max and other modes): Parameter aggregation modes; internal, hard, no use.
- Performance levels that swap DSP plugins per voice: performance-level plumbing; nothing a mod author would call.
- Playlist choose and shuffle: internal playlist helper.
- Writing and reading the audio recorder event stream: internal recorder plumbing.
- City music resource format: resource format only, hard, low value.
- Sample banks, instrument zones and voice templates loaded from resources: engine internals (voice templates, instrument banks).
- Voice container plugin bindings and submix connections: engine internals (voice container bindings).
- Sample groups and random pick: EAPD sample group internals.
- Pause a sound instance through the mix mode path: one call in a shared path; nothing separable.
- Audio system creation, init, and shutdown: engine create/init/shutdown; not a mod feature.
- Audio worker thread, tick loop and init/shutdown entry points: audio thread entry points; not a mod feature.
- Audio clock and performance counter: clock helper only.
- Audio tuning values TuneA and TuneB: two tuning floats with unknown meaning.
- Read and set audio properties by id: one property id with unknown use.
- Audio window pulse: single function, purpose inferred.
- Civ specialty set and city music created on first use: unclear single stub.
- Interactive ornament sound events: ornament events map to unclear tags.
- Audio cues and listener hooks from animation: small shims already covered by the creature sound and play-sound findings.
- Read camera position and audio anchor: camera position, not audio; covered by other camera work.
- Time-based fade and looped effect controller tied to an owner object: UI-space fade helper, unclear.
- Global audio parameter (intensity-style) setter: setter with unknown ids and caller-supplied values.
- Trixie track lists as XML: merged into another finding.
- Property bags for audio tuning and resource data (read, write, typed getters): merged into another finding.
- Piecewise-linear response curves (volume versus distance or any input): merged into another finding.
- Footstep sound name suffix by surface type: merged into another finding.
- Mouth and voice sound name selection: merged into another finding.
- Type priorities for sound categories: merged into another finding.
- Main thread to audio thread command queue: merged into another finding.
- Play a named sound at a world position: merged into another finding.
- Audio preferences: volumes, sound quality and speaker mode: merged into another finding.
- Start a 3D sound by name: merged into another finding.
