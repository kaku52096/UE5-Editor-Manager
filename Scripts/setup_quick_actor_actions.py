"""Generate the Quick Actor Actions Designer layout in UE 5.7.

After building the editor module, close the target Designer and utility tab.
Run this file from Tools > Execute Python Script. An existing layout is never replaced.
"""

import unreal


ASSET = "/SuperManager/WBP_QuickActorActions"


def margin(x=0, y=0):
    return unreal.Margin(left=x, top=y, right=x, bottom=y)


def build_layout(blueprint, bridge, state):
    # Keep strong Python references until the Designer owns the entire hierarchy.
    controls = {}

    def make(control_type, name):
        control = bridge.create_control(blueprint, control_type.static_class(), name)
        if not control:
            raise RuntimeError(f"Cannot create {name}. Check the Blueprint for name conflicts.")
        controls[name] = control
        return control

    def label(name, value, size=10, justify=unreal.TextJustify.LEFT):
        text = make(unreal.TextBlock, name)
        text.set_text(value)
        font = text.get_editor_property("font")
        font.set_editor_property("size", size)
        text.set_font(font)
        text.set_editor_property("justification", justify)
        text.set_auto_wrap_text(True)
        return text

    def line(parent, child, padding=4):
        slot = parent.add_child_to_vertical_box(child)
        slot.set_padding(margin(0, padding))

    def column(row, child, weight):
        slot = row.add_child_to_horizontal_box(child)
        slot.set_size(unreal.SlateChildSize(value=weight, size_rule=unreal.SlateSizeRule.FILL))
        slot.set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_CENTER)
        slot.set_padding(margin(3, 0))

    def field(parent, key, title, value):
        row = make(unreal.HorizontalBox, key + "Row")
        line(parent, row)
        column(row, label(key + "Label", title), 0.43)
        column(row, value, 0.57)

    def button(name, caption, tooltip):
        control = make(unreal.EditorUtilityButton, name)
        control.set_tool_tip_text(tooltip)
        content = label(name + "Caption", caption, justify=unreal.TextJustify.CENTER)
        slot = control.add_child(content)
        slot.set_horizontal_alignment(unreal.HorizontalAlignment.H_ALIGN_FILL)
        slot.set_padding(margin(5, 5))
        return control

    def section_body(parent, key, title):
        area = make(unreal.ExpandableArea, key + "Section")
        body = make(unreal.VerticalBox, key + "Body")
        bridge.set_section_content(area, label(key + "Header", title, 11), body)
        area.set_is_expanded(True)
        line(parent, area)
        return body

    def transform_panel(parent, key, category, action, caption, tooltip):
        view = make(unreal.DetailsView, key + "SettingsView")
        view.set_editor_property("categories_to_show", [unreal.Name(category)])
        view.set_editor_property("show_scroll_bar", False)
        line(parent, view)
        line(parent, button(action + "Button", caption, tooltip))

    # The existing flat layout already owns the settings views and buttons.
    regroup = state == "Regroup"
    transforms = make(unreal.VerticalBox, "ActorTransformGroups" if regroup else "ActorTransformSections")
    duplication = section_body(transforms, "Duplication", "Duplication")
    randomize = section_body(transforms, "Randomize", "Randomize")
    if not regroup:
        transform_panel(duplication, "Linear", "Linear", "LinearDuplicate", "Linear Duplicate",
                        "Repeat the selection along a world axis or a custom step.")
        transform_panel(duplication, "Grid", "Grid", "GridDuplicate", "Grid Duplicate",
                        "Repeat in the selected grid plane. The original occupies the first cell.")
        transform_panel(randomize, "Random", "NoCategory", "Randomize", "Randomize Selected Actors",
                        "Apply the enabled offsets and scale factors to the current selection.")

    if state != "Ready":
        root = transforms
    else:
        # A single scroll owner and fill-width slots follow the docked tab's width.
        root = make(unreal.ScrollBox, "QuickActorActionsScroll")
        main = make(unreal.VerticalBox, "QuickActorActionsContent")
        root.add_child(main).set_padding(margin(10, 8))
        line(main, label("ActorActionsTitle", "Quick Actor Actions", 15, unreal.TextJustify.CENTER), 6)
        field(main, "Selected", "Selected Actors", label("SelectedCountText", "0", justify=unreal.TextJustify.RIGHT))

        body = section_body(main, "Selection", "Selection")

        mode = make(unreal.EditorUtilityComboBoxString, "SelectionModeCombo")
        mode.set_editor_property("default_options", ["Replace", "Add", "Remove"])
        mode.set_editor_property("selected_option", "Replace")
        mode.set_editor_property("font", controls["SelectedLabel"].get_editor_property("font"))
        mode.set_tool_tip_text("Replace, add to, or remove from the current selection.")
        field(body, "Mode", "Selection Mode", mode)
        name = make(unreal.EditorUtilityEditableTextBox, "NameInput")
        name.set_hint_text("Actor label contains...")
        name.set_tool_tip_text("Edit the suggested name. Selecting actors in the level updates it.")
        field(body, "Search", "Name", name)
        line(body, button("SelectByNameButton", "Select By Name", "Match actor labels, ignoring case."))

        gap = make(unreal.Spacer, "ReferencesGap")
        gap.set_size(unreal.Vector2D(0, 8))
        line(body, gap, 0)
        field(body, "Reference", "Reference Actors",
              label("ReferenceCountText", "0 (Live)", justify=unreal.TextJustify.RIGHT))
        refs = make(unreal.HorizontalBox, "ReferenceButtons")
        line(body, refs)
        column(refs, button("CaptureReferencesButton", "Capture References",
                            "Pin the selected actors for mesh and material matching."), 0.68)
        column(refs, button("ClearReferencesButton", "Clear",
                            "Use the current selection as references again."), 0.32)
        line(body, button("SelectSameMeshButton", "Select Same Mesh",
                          "Match any static mesh used by the reference actors."))
        line(body, button("SelectSameMaterialButton", "Select Same Material",
                          "Match a material or instance in any mesh slot."))
        line(main, transforms, 0)

    if not bridge.install_layout(blueprint, root):
        raise RuntimeError("Layout compilation failed. Check the Output Log. The asset was not saved.")


def main():
    bridge = getattr(unreal, "QuickActorLayoutLibrary", None)
    if bridge is None:
        raise RuntimeError("Build the SuperManager editor module and restart Unreal Editor first.")
    blueprint = unreal.load_asset(ASSET)
    if not blueprint:
        raise RuntimeError(f"Widget Blueprint not found: {ASSET}")

    state = bridge.check_layout(blueprint)
    if state == "Installed":
        unreal.log(f"{ASSET} already has a layout. Keeping all Designer edits.")
        return
    if state not in ("Ready", "Upgrade", "Regroup"):
        raise RuntimeError(state)

    with unreal.ScopedEditorTransaction("Build Quick Actor Actions layout"):
        build_layout(blueprint, bridge, state)
    if not unreal.EditorAssetLibrary.save_loaded_asset(blueprint, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {ASSET}. Check asset permissions.")
    unreal.log(f"Layout ready. Run Editor Utility Widget on {ASSET}.")


if __name__ == "__main__":
    main()
