"""Set the initial grounded flight push without changing trajectory or damage."""
import unreal
for suffix in ('','_HellGirl'):
    for index in range(1,4):
        flight=unreal.load_asset(f'/Game/Combat/Saber/FlyingBlade/DA_Saber_FlyingBlade_04_{index:02d}{suffix}')
        assert flight
        flight.set_editor_property('knockback_speed',220.)
        flight.set_editor_property('knockback_duration',.15)
        assert unreal.EditorAssetLibrary.save_loaded_asset(flight,False)
print('SABER_FLYING_BLADE_KNOCKBACK_CONFIGURED')
