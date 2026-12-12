"""Verify real HUD text across neutral/five affinities and live profile replacement."""
import json
import time
import traceback
from pathlib import Path
import unreal

class ElementHUDCheck:
    def __init__(self):
        self.level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor(), 'End existing PIE before running this check'
        self.editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)

        self.perf=unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
        self.throttle=self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',False)
        self.report={'samples':[]}
        self.deadline=time.monotonic()+60
        self.next=time.monotonic()+.2
        self.step=0
        self.widget=None
        self.elements=None
        self.original_profile=None
        self.types=[unreal.AscendElement.WIND,unreal.AscendElement.THUNDER,unreal.AscendElement.WATER,
                    unreal.AscendElement.FIRE,unreal.AscendElement.EARTH]
        self.handle=unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()

    def sample(self,selected,expected):
        values=[self.widget.get_affinity_value(e) for e in self.types]
        texts=[str(self.widget.get_displayed_affinity_text(e)) for e in self.types]
        assert all(texts), 'All five rows must be rendered'
        for element,value in zip(self.types,values):
            assert abs(value-self.elements.get_affinity(element))<.001,(element,value,selected,expected)
        self.report['samples'].append({'element':str(selected),'values':values,'texts':texts})

    def close(self):
        unreal.unregister_slate_post_tick_callback(self.handle)
        if self.elements:
            self.elements.set_element_profile(self.original_profile)
            self.elements.set_element(unreal.AscendElement.NONE)
        self.level.editor_request_end_play()
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',self.throttle)
        path=Path(unreal.Paths.project_saved_dir(),'ElementHUDPIE.json')
        path.write_text(json.dumps(self.report,ensure_ascii=False,indent=2),encoding='utf-8')
        print('ELEMENT_HUD_PIE',self.report)

    def tick(self,dt):
        if time.monotonic()<self.next:return
        self.next=time.monotonic()+.5
        try:
            assert time.monotonic()<self.deadline,'Timed out waiting for HUD'
            if not self.widget:
                self.world=self.editor.get_game_world()
                if not self.world:return
                self.pc=unreal.GameplayStatics.get_player_controller(self.world,0)
                if not self.pc or not self.pc.get_controlled_pawn():return
                widgets=unreal.WidgetLibrary.get_all_widgets_of_class(self.world,unreal.AscendElementAffinityWidget,False)
                if not widgets:return
                assert len(widgets)==1,'Duplicate affinity HUDs'
                self.widget=widgets[0]
                self.elements=self.pc.get_controlled_pawn().get_component_by_class(unreal.AscendElementComponent)
                self.original_profile=self.elements.get_editor_property('profile')
                unreal.GameplayStatics.set_game_paused(self.world,True)
                self.profile=unreal.new_object(unreal.AscendElementProfile)
                assert self.elements.set_element_profile(self.profile)
            if self.step==0:
                assert self.elements.get_element()==unreal.AscendElement.NONE
                self.sample(unreal.AscendElement.NONE,0)
                unreal.SystemLibrary.execute_console_command(self.world,'Shot showui filename=ElementHUD_Neutral.png -nosuffix',self.pc)
            elif self.step<=5:
                element=self.types[self.step-1]
                assert self.elements.set_element(element)
                self.sample(element,10)
            elif self.step==6:
                assert self.elements.set_element(unreal.AscendElement.FIRE)
                assert self.elements.set_affinity(unreal.AscendElement.FIRE,35)
                self.sample(unreal.AscendElement.FIRE,35)
                assert '35' in str(self.widget.get_displayed_affinity_text(unreal.AscendElement.FIRE))
                unreal.SystemLibrary.execute_console_command(self.world,'Shot showui filename=ElementHUD_Fire.png -nosuffix',self.pc)
            elif self.step==7:
                assert self.elements.set_element(unreal.AscendElement.NONE)
                self.sample(unreal.AscendElement.NONE,0)
                assert self.widget.get_visibility()==unreal.SlateVisibility.HIT_TEST_INVISIBLE
                self.report['status']='passed'
                self.close()
            self.step+=1
        except Exception:
            self.report['status']='failed'
            self.report['error']=traceback.format_exc()
            self.close()

unreal._element_hud_check=ElementHUDCheck()
