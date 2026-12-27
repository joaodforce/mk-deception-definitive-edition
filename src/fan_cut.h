/* Kitana's second fan takes the head off (src/lent_fatal.c flies it) */
void fan_beheads(PlyrInfo* him) {
    extern MkObj* limb_sever_pop_head_up(PlyrInfo*, float, float, float, float);
    victim_info = him; memset(streams, 0, sizeof streams);
    MkObj* head = limb_sever_pop_head_up(him, 0, 0.065f, 0, -0.0028f);
    if (head) {         /* up, and down again past the camera */
        Vec way; xz_unit_vector(&way, &plyr_obj->pos.value, &his_obj->pos.value); const float side = plyr_obj->flags.bit0A_6 ? 0.018f : -0.018f;
        head->pos_vel.x = way.x * 0.012f + way.z * side; head->pos_vel.z = way.z * 0.012f - way.x * side; head->ang_vel = (Vec){-0.09f, 0.05f, 0.03f};
    }
    else { obj_set_bone_collapse_flag(his_obj, HEAD); for (int i = 0; i < 6; i++) piece(i < 3 ? MEAT_MEDIUM : MEAT_SMALL, his_obj, NECK, 0.05f); }       /* a fighter in one piece: it is gone in a burst */
    spray(LARGE | BURST_FAST | GLOP, his_obj, NECK, his_pdata); plyr_bleed_large_ext(his_pdata, NECK, his_pdata);
    stream(0, his_pdata, his_obj, NECK, none, (Vec){0, 0.75f, 0}); stream(1, his_pdata, his_obj, NECK, none, (Vec){0.15f, 0.5f, -0.1f});
    random_hit(5); snd_req(SOUND_RIP); shake_camera(3, 0.03f);
}
