// Auto-generated Reading Guide study data (0 bundled Scripture texts; verses loaded live from g_bib[0]).
#ifndef GUIDE_DATA_H
#define GUIDE_DATA_H

#define GUIDE_COUNT 20
#define GUIDE_MAX_VERSES 5

typedef struct {
	unsigned char b, c, v1, v2;
	const char *ctx;
	const char *readMore;
} GuideVerse;

typedef struct {
	const char *title;
	int isSpecial;
	int nVerses;
	GuideVerse verses[GUIDE_MAX_VERSES];
	const char *observe;
	const char *truth;
	const char *apply;
	const char *reflect;
	const char *pray;
} GuideLesson;

enum {
	GT_GUIDES = 0,
	GT_GOOD_NEWS_SUB,
	GT_HUB_PROMPT,
	GT_NAVIGATE,
	GT_ALL_FEELINGS,
	GT_TOPIC,
	GT_MY_NOTES,
	GT_OPEN_VERSE,
	GT_EDIT_NOTE,
	GT_OPEN_READER,
	GT_EDIT,
	GT_H_READ,
	GT_H_OBSERVE,
	GT_H_TRUTH,
	GT_H_APPLY,
	GT_H_REFLECT,
	GT_H_PRAY,
	GT_H_NOTES,
	GT_S_OBSERVE,
	GT_S_TRUTH,
	GT_S_APPLY,
	GT_S_REFLECT,
	GT_NOTES_PH,
	GT_NO_VERSE,
	GT_NO_BIBLE_L1,
	GT_NO_BIBLE_L2,
	GT_NOTE_SAVED,
	GT_NOTE_CLEARED,
	GT_CRISIS,
	GT_COUNT
};

static const char *GUIDE_UI_EN[GT_COUNT] = {
	"guides",
	"Start here: God's love, grace, and new life in Jesus",
	"Bible Reading Guide when you're feeling: ",
	"Navigate",
	"All Feelings",
	"Topic",
	"My Notes",
	"Open Verse",
	"Edit Note",
	"Open in Reader",
	"Edit",
	"1. READ",
	"2. OBSERVE",
	"3. KEY TRUTH",
	"4. APPLY",
	"5. REFLECT",
	"6. PRAY",
	"7. MY NOTES",
	"Look closely",
	"What it means",
	"Do this",
	"Think and journal",
	"Tap or press X to add your personal notes...",
	"Install a Bible version to read this verse.",
	"No Bible installed yet.",
	"Download or import a Bible first.",
	"Note saved",
	"Note cleared",
	"If you're in crisis or thinking about hurting yourself, please call or text 988 (US) or reach local emergency services right now."
};

static const GuideLesson GUIDE_LESSONS[GUIDE_COUNT] = {
	{
		"The Good News", 1, 5, {
			{43, 3, 16, 16, "Context: Jesus is speaking at night with Nicodemus, a respected teacher, explaining how deeply God loves the world and why he sent his Son.", "Read it in the Bible: John 3:1-21. Whole chapter: John 3."},
			{45, 5, 8, 8, "Context: Paul explains that God didn't wait for us to clean ourselves up first; Christ died for us while we were still sinners.", "Read it in the Bible: Romans 5:1-11. Whole chapter: Romans 5."},
			{49, 2, 8, 9, "Context: Paul reminds the Ephesian believers that salvation is a pure gift received by faith, never something we can boast about earning.", "Read it in the Bible: Ephesians 2:1-10. Whole chapter: Ephesians 2."},
			{45, 10, 9, 9, "Context: Paul sums up how anyone steps into this rescue: trusting in your heart that God raised Jesus from the dead and confessing him as Lord.", "Read it in the Bible: Romans 10:8-13. Whole chapter: Romans 10."},
			{47, 5, 17, 17, "Context: Paul writes to the Corinthians about what changes when someone belongs to Christ: the old life passes away, and everything becomes new.", "Read it in the Bible: 2 Corinthians 5:14-21. Whole chapter: 2 Corinthians 5."},
		},
		"What moved God to send his Son in John 3:16 and Romans 5:8? Why can't salvation be earned by our own efforts in Ephesians 2:8-9?",
		"You don't earn God's love by fixing yourself first. Jesus took your sin, rose again, and offers full forgiveness and new life as a free gift.",
		"If you've never trusted Jesus or you've drifted far from him, stop trying to earn your way back. Receive his grace by faith today and tell someone you trust.",
		"Am I trying to prove myself worthy before coming to God, or am I resting in what Jesus already finished on the cross?",
		"Lord Jesus, thank you for loving me enough to die in my place and rise again. I confess I cannot save myself or fix my own heart. I trust you as my Savior and Lord, thank you for forgiving me, and ask you to make me new and lead my life from today on. Amen."
	},
	{
		"Anxious", 0, 5, {
			{50, 4, 7, 7, "Context: Paul wrote this letter while jailed for preaching about Jesus. He was writing to his friends in the city of Philippi, urging them to bring every worry to God in prayer. The peace he describes is God's calm guarding your heart even when circumstances haven't changed.", "Read it in the Bible: Philippians 4:4-9. Whole letter: Philippians 1-4."},
			{60, 5, 7, 7, "Context: Peter wrote to Christians who were being mocked and mistreated for their faith. Just before this verse he tells them to be humble and trust God to lift them up in time. Casting your cares on God means handing him your worries because he truly cares about you.", "Read it in the Bible: 1 Peter 5:5-11. Whole letter: 1 Peter 1-5."},
			{23, 41, 10, 10, "Context: God spoke this through the prophet Isaiah to Israel, who were afraid of powerful enemy nations. He reminds them he chose them and hasn't abandoned them. The promise is his presence and help, not the absence of trouble.", "Read it in the Bible: Isaiah 41:8-20. Context: Isaiah 40-41."},
			{23, 26, 3, 3, "Context: This is part of a song God's people will sing after being rescued. It says a person whose mind keeps leaning on God is held in deep, steady peace, because God is a rock that never moves.", "Read it in the Bible: Isaiah 26:1-12. Context: Isaiah 25-26."},
			{40, 6, 34, 34, "Context: Jesus was teaching a large crowd on a hillside, in what's called the Sermon on the Mount. He had just said not to worry about food, clothes, or money because God feeds the birds and clothes the flowers. This verse is the conclusion: deal with today and leave tomorrow to God.", "Read it in the Bible: Matthew 6:25-34. Whole sermon: Matthew 5-7."},
		},
		"What does Paul say to bring to God, and what does God give in return (Phil 4:6-7)? What does Jesus tell us not to do in Matthew 6:34?",
		"You don't have to carry tomorrow. Hand it to God in prayer and take today one step at a time.",
		"Write down your top three worries. Pray over each one by name, then cross it out as handed over.",
		"Which worry do you keep taking back after you give it to God? What would trusting him with it look like today?",
		"Father, you are mighty and near, and you hold tomorrow in your hands. I confess I keep trying to control what only you can, and I take my worries back again and again. Thank you for caring for me, for your peace that I can't explain, and for every time you've carried me before. Please quiet my racing thoughts, give me your peace today, and help me trust you one step at a time. In Jesus' name, amen."
	},
	{
		"Sad", 0, 5, {
			{19, 34, 18, 18, "Context: David wrote this after escaping a dangerous situation among his enemies. He praises God for rescuing him and says God is especially near to people who are crushed and humble.", "Read it in the Bible: Psalm 34. Background: 1 Samuel 21:10-22:1."},
			{19, 30, 5, 5, "Context: David wrote this song of thanks after God healed him and pulled him back from the edge of death. He says God's anger is brief but his favor lasts, and a night of crying can end in joy.", "Read it in the Bible: Psalm 30 (the whole psalm)."},
			{40, 5, 4, 4, "Context: Jesus opened his Sermon on the Mount with blessings, called the Beatitudes, for people the world overlooks. He says those who grieve are blessed because God himself will comfort them.", "Read it in the Bible: Matthew 5:1-12. Whole sermon: Matthew 5-7."},
			{19, 147, 3, 3, "Context: This psalm praises God for rebuilding Jerusalem and bringing home people who had been scattered. It says the God who counts the stars also heals broken hearts and bandages their wounds.", "Read it in the Bible: Psalm 147 (the whole psalm). Background: Nehemiah 1-6."},
			{66, 21, 4, 4, "Context: John saw a vision of the end of time: a new heaven and a new earth where God lives with his people. This verse promises that God will wipe away every tear and that death, mourning, crying, and pain will be gone.", "Read it in the Bible: Revelation 21:1-7. Whole vision: Revelation 21-22."},
		},
		"Who does the Lord draw near to in Psalm 34:18? What future does Revelation 21:4 promise?",
		"God is close when you're hurting. Sorrow is real, but it isn't the end of the story.",
		"Tell God exactly how you feel, in your own words. Then read Psalm 34 slowly and let it be your prayer.",
		"Where have you seen God comfort you before? What would it mean to believe he is near right now?",
		"Lord, you are close to the brokenhearted and full of compassion. I confess I've pulled away from you when I hurt, and I've let sadness tell me I'm alone. Thank you for staying near, for every comfort you've sent, and for the promise that joy comes. Please comfort me, heal what is broken in me, and sit with me in this. In Jesus' name, amen."
	},
	{
		"Afraid", 0, 5, {
			{19, 56, 3, 3, "Context: David wrote this when the enemy Philistines had captured him in the city of Gath and he feared for his life. He says that when he is afraid, he chooses to trust God.", "Read it in the Bible: Psalm 56. Background: 1 Samuel 21:10-15."},
			{55, 1, 7, 7, "Context: Paul wrote this near the end of his life, from prison, to Timothy, a younger leader who seemed timid. He reminds Timothy that the Spirit God gave him brings power, love, and self-control, not fear.", "Read it in the Bible: 2 Timothy 1:3-14. Whole letter: 2 Timothy 1-4."},
			{6, 1, 9, 9, "Context: Moses had just died, and God commissioned Joshua to lead Israel into the Promised Land, a huge and scary job. God told him to be strong and courageous because God himself would be with him wherever he went.", "Read it in the Bible: Joshua 1:1-9. Whole chapter: Joshua 1."},
			{19, 27, 1, 1, "Context: David wrote this when enemies were closing in. He says that since God is his light, his salvation, and his stronghold, he has nothing to be afraid of.", "Read it in the Bible: Psalm 27 (the whole psalm)."},
			{23, 43, 1, 1, "Context: God speaks to Israel, who would face exile and hardship. He reminds them that he made them, bought them back, and knows them by name, so they don't need to fear.", "Read it in the Bible: Isaiah 43:1-7. Whole chapter: Isaiah 43."},
		},
		"Which verses name a reason not to fear (who is with you, who called you, who gives power)? Which one speaks to you most?",
		"Fear is real, but God is bigger. You are never facing it alone.",
		"Name the fear out loud in prayer. Then take one small, brave step you've been avoiding.",
		"What are you afraid of losing or facing? How does God's promise to be with you change how that looks?",
		"God, you are my light and my salvation, and nothing is bigger than you. I confess I've let fear speak louder than your promises, and I've avoided what you asked me to face. Thank you for calling me by name and for always being with me. Please give me courage and a sound mind, and help me take the next step even while I'm afraid. In Jesus' name, amen."
	},
	{
		"Angry", 0, 5, {
			{49, 4, 26, 26, "Context: Paul is teaching the church how to live differently now that they follow Jesus. Anger itself isn't banned, but he says not to let it turn into sin and not to hold on to it overnight.", "Read it in the Bible: Ephesians 4:25-32. Context: Ephesians 4-5."},
			{20, 15, 1, 1, "Context: Proverbs is a book of short wisdom sayings, many from Solomon. This one says a gentle reply cools a conflict, while harsh words make it worse.", "Read it in the Bible: Proverbs 15:1-4. Whole chapter: Proverbs 15."},
			{59, 1, 19, 20, "Context: James wrote to Christians scattered by hardship. He says to listen first, speak slowly, and be slow to anger, because human anger doesn't produce the kind of life God wants.", "Read it in the Bible: James 1:19-27. Whole chapter: James 1."},
			{20, 16, 32, 32, "Context: Another wisdom saying from Proverbs: a person who controls their temper is stronger than a mighty soldier who captures a city.", "Read it in the Bible: Proverbs 16:28-33. Whole chapter: Proverbs 16."},
			{45, 12, 21, 21, "Context: Paul is explaining how Christians should treat people who wrong them: don't take revenge, leave justice to God, and answer evil by doing good.", "Read it in the Bible: Romans 12:14-21. Whole chapter: Romans 12."},
		},
		"What do these verses say about how to handle anger (speed, words, timing)? What does Romans 12:21 say to do instead of retaliating?",
		"Anger isn't the sin, what you do with it is. Slow down, soften your words, and let God handle justice.",
		"Before you respond to whatever stirred this up, pause and pray. Then choose one calm, honest sentence to say, or let it go.",
		"What is underneath your anger: hurt, fear, or injustice? What would it look like to leave justice to God?",
		"Lord, you are slow to anger and rich in mercy, and you are a just judge. I confess my anger has led to sharp words and bitter thoughts, and I haven't left justice to you. Thank you for your patience with me and for forgiving me far more than I've had to forgive. Please calm my heart, show me what's under my anger, and help me answer gently and overcome evil with good. In Jesus' name, amen."
	},
	{
		"Lonely", 0, 5, {
			{5, 31, 6, 6, "Context: Moses, about to die, spoke to Israel before they entered the land he wouldn't enter himself. He told them to be strong because God would go ahead of them and never leave them.", "Read it in the Bible: Deuteronomy 31:1-8. What happened next: Joshua 1:1-9."},
			{40, 28, 20, 20, "Context: These are Jesus' last words to his disciples after his resurrection. He sends them to teach people of every nation and promises to be with them always.", "Read it in the Bible: Matthew 28:16-20. Whole chapter: Matthew 28."},
			{19, 68, 6, 6, "Context: David's psalm praises God as a father to the fatherless and a defender of widows. This verse says God gives lonely people a family and sets prisoners free.", "Read it in the Bible: Psalm 68:1-10. Whole psalm: Psalm 68."},
			{19, 139, 7, 7, "Context: David reflects that God knows everything about him. He asks where he could go to escape God's presence and finds the answer is nowhere, because God is there even in the dark.", "Read it in the Bible: Psalm 139:1-12. Whole psalm: Psalm 139."},
			{58, 13, 5, 5, "Context: This comes from the closing instructions of a letter to Christians under pressure. It says to be content with what you have, because God has promised he will never leave or abandon you.", "Read it in the Bible: Hebrews 13:1-8. Context: Hebrews 12-13."},
		},
		"How many times do these verses say God will not leave or forsake you? What does Psalm 68:6 say God does for the solitary?",
		"You may feel alone, but God has promised to stay. Turn to him; he is already with you.",
		"Talk to God out loud as if he were sitting beside you. Read Psalm 139 slowly and remind yourself that you are known.",
		"When do you feel most alone? What would it be like to talk to God as a present friend in that moment?",
		"God, you are always present, and there is nowhere I can go that you aren't there. I confess I've let loneliness convince me no one cares, and I've forgotten that you are here. Thank you for never leaving me and for calling me your own. Please make me aware of your presence, fill the empty places in my heart, and help me rest in knowing I belong to you. In Jesus' name, amen."
	},
	{
		"Tired", 0, 5, {
			{40, 11, 28, 28, "Context: Jesus had been rejected by some towns and by religious leaders who piled heavy rules on people. He invited the tired and burdened to come to him for rest instead.", "Read it in the Bible: Matthew 11:25-30. Context: Matthew 11-12."},
			{23, 40, 31, 31, "Context: God comforts Israel, who felt forgotten in exile. He says he never gets tired, and that those who trust and wait on him will get new strength.", "Read it in the Bible: Isaiah 40:27-31. Whole chapter: Isaiah 40."},
			{48, 6, 9, 9, "Context: Paul tells the churches of Galatia not to give up doing good, because there will be a harvest at the right time if they don't quit.", "Read it in the Bible: Galatians 6:1-10. Whole chapter: Galatians 6."},
			{19, 23, 2, 3, "Context: David, who had been a shepherd, pictures God as his shepherd who gives him rest, guides him, and renews him.", "Read it in the Bible: Psalm 23 (the whole psalm). Compare: John 10:1-18."},
			{23, 40, 29, 29, "Context: This is part of the same comfort passage to exiled Israel: God gives strength to those who are worn out and adds power to those who have none.", "Read it in the Bible: Isaiah 40:27-31. Whole chapter: Isaiah 40."},
		},
		"Who invites the weary in Matthew 11:28, and what does he offer? What do those who wait on the LORD receive in Isaiah 40:31?",
		"Rest isn't weakness. God invites you to bring your exhaustion to him and be renewed.",
		"Take real rest: sleep, a walk, time offline. Put down one thing you don't have to carry.",
		"What are you doing in your own strength that you could hand to God? What would real rest look like for you?",
		"Jesus, you are the giver of rest and the strength of the weary. I confess I've run on my own strength and haven't made room to rest or to ask for help. Thank you for inviting me to come as I am and for renewing me again and again. Please give me real rest, renew my strength, and show me what to put down. In Jesus' name, amen."
	},
	{
		"Guilty", 0, 5, {
			{62, 1, 9, 9, "Context: John writes to Christians about living honestly before God. He says that if we admit our sins, God forgives us and cleans us up, because he is faithful and fair.", "Read it in the Bible: 1 John 1:5-2:2. Context: 1 John 1-2."},
			{45, 8, 1, 1, "Context: After describing his own struggle with sin in Romans 7, Paul declares that people who belong to Jesus are no longer under God's condemnation.", "Read it in the Bible: Romans 8:1-17. Context: Romans 7-8."},
			{19, 103, 12, 12, "Context: David praises God for being compassionate and slow to anger. He says God removes our sins from us as far as the east is from the west, which is as far as two directions can get.", "Read it in the Bible: Psalm 103:8-14. Whole psalm: Psalm 103."},
			{19, 51, 10, 10, "Context: David prayed this after the prophet Nathan confronted him about his sin with Bathsheba and the death of her husband. He asks God for a clean heart and a fresh start.", "Read it in the Bible: Psalm 51. Background: 2 Samuel 11-12."},
			{23, 1, 18, 18, "Context: God calls Judah, who had turned away from him, to come and talk it out with him. He offers to make their stained sins as white as snow if they return.", "Read it in the Bible: Isaiah 1:10-20. Whole chapter: Isaiah 1."},
		},
		"What does God do with confessed sin in 1 John 1:9 and Psalm 103:12? What does Romans 8:1 say about condemnation?",
		"Confess it honestly and take the forgiveness already offered. In Christ the verdict is not guilty.",
		"Confess it plainly to God, then accept forgiveness as done. If you wronged someone, plan to make it right.",
		"Are you carrying guilt God has already forgiven? What would it look like to stop punishing yourself?",
		"Father, you are holy, and you are rich in mercy and forgiveness. I confess my sin to you plainly, without excuses, and I'm sorry for the harm I've caused. Thank you that Jesus took my condemnation and that you remove my sins as far as the east is from the west. Please cleanse me, give me a clean heart, and show me how to make things right with anyone I've hurt. In Jesus' name, amen."
	},
	{
		"Hopeless", 0, 4, {
			{24, 29, 11, 11, "Context: Jeremiah wrote this letter to Jewish exiles taken to Babylon. God told them to settle there and promised that after seventy years he would bring them home. The hope is real, but it came after a long wait.", "Read it in the Bible: Jeremiah 29:1-14. Whole chapter: Jeremiah 29."},
			{45, 15, 13, 13, "Context: Paul prays a blessing over the church in Rome, a mix of Jewish and non-Jewish believers. He asks God to fill them with joy, peace, and hope.", "Read it in the Bible: Romans 15:7-13. Whole chapter: Romans 15."},
			{25, 3, 22, 23, "Context: This was written after Jerusalem was destroyed. In the middle of deep grief, the writer remembers that God's love hasn't ended and his mercy is new every morning.", "Read it in the Bible: Lamentations 3:19-33. Whole chapter: Lamentations 3."},
			{19, 42, 11, 11, "Context: The writer feels downcast and far from God, so he talks to his own soul and tells it to hope in God. Psalms 42 and 43 are one prayer that repeats this line.", "Read it in the Bible: Psalms 42 and 43 together."},
		},
		"What do God's mercies do each morning (Lam 3:22-23)? How does Psalm 42:11 answer a downcast soul?",
		"Your situation isn't the last word. God's mercy starts fresh every day, and there is a future with him.",
		"Write down one true thing about God's faithfulness each time hope feels far away. Read Lamentations 3:19-33 slowly.",
		"What makes the future feel closed? What would hope in God, even a small amount, change?",
		"God of hope, your mercies never fail and your faithfulness is new every morning. I confess I've let despair tell me nothing will change, and I've stopped looking to you. Thank you for being with me in the dark and for every small sign of your care. Please fill me with hope, carry me through, and remind me that your mercy never runs out. In Jesus' name, amen."
	},
	{
		"Overwhelmed", 0, 5, {
			{19, 61, 2, 2, "Context: David calls out to God from far away, with a heart that feels overwhelmed, asking God to set him on a rock that is higher than he can reach alone.", "Read it in the Bible: Psalm 61 (the whole psalm)."},
			{19, 46, 10, 10, "Context: The psalm describes earthquakes, wars, and chaos, yet says God is a refuge. 'Be still' here means stop panicking and striving, and remember that God is in charge.", "Read it in the Bible: Psalm 46 (the whole psalm)."},
			{19, 46, 1, 1, "Context: This is the first line of the same psalm. It says God is a refuge and strength, and a help that is always close in trouble.", "Read it in the Bible: Psalm 46 (the whole psalm)."},
			{23, 43, 2, 2, "Context: God promises Israel his presence in floods and fire. He doesn't say they won't go through hard things, he says they won't go through them alone and won't be destroyed.", "Read it in the Bible: Isaiah 43:1-7. Whole chapter: Isaiah 43."},
			{19, 55, 22, 22, "Context: David wrote this when a close friend had betrayed him and he felt crushed. He tells people to hand their burdens to God, who will hold them up.", "Read it in the Bible: Psalm 55. Betrayal described in verses 12-14."},
		},
		"What command does God give in Psalm 46:10? Where does God say he'll be in Isaiah 43:2? What does Psalm 55:22 say to do with burdens?",
		"Stop trying to hold it all. Be still, hand over the load, and let God be your steady ground.",
		"List everything on your plate. Pray over the list, then choose just the one next step and leave the rest.",
		"What are you trying to control that you can't? What would being still before God look like?",
		"Lord, you are my rock and my refuge, higher than anything that overwhelms me. I confess I've tried to carry everything and control what I can't, and I've forgotten to be still. Thank you that you carry my burdens and that you are with me in every storm. Please quiet my mind, help me be still, and show me the one next step to take today. In Jesus' name, amen."
	},
	{
		"Weak", 0, 4, {
			{50, 4, 13, 13, "Context: Paul wrote this from prison, saying he had learned to be content whether he had plenty or little. The strength he means is strength to get through any situation with Christ's help.", "Read it in the Bible: Philippians 4:10-20. Whole chapter: Philippians 4."},
			{47, 12, 9, 9, "Context: Paul had a painful 'thorn in the flesh' and asked God three times to take it away. God said no, but promised enough grace, because his power shows best in weakness.", "Read it in the Bible: 2 Corinthians 12:1-10. Context: 2 Corinthians 11-12."},
			{19, 73, 26, 26, "Context: Asaph almost lost his faith watching wicked people do well, until he went into God's sanctuary and saw the bigger picture. He says even when he fails, God is his strength.", "Read it in the Bible: Psalm 73 (the whole psalm)."},
			{16, 8, 10, 10, "Context: The Israelites had returned to Jerusalem and heard God's law read aloud, and they wept. Nehemiah told them to celebrate instead, because the joy of the LORD would be their strength.", "Read it in the Bible: Nehemiah 8:1-12. Whole chapter: Nehemiah 8."},
		},
		"What does Paul learn about weakness in 2 Corinthians 12:9? Where does your strength come from in Philippians 4:13 and Nehemiah 8:10?",
		"Your weakness is where God's strength shows up best. You don't have to be enough on your own.",
		"Ask God for strength before you face the hardest thing in front of you, and admit your limits to him.",
		"Where are you pretending to be strong? How could God's strength show up in your weakness?",
		"Lord, you are strong when I am weak, and you are the strength of my heart. I confess I've pretended to be strong and relied on myself instead of you. Thank you that your grace is enough and that your power shows in my weakness. Please strengthen me for what's ahead and give me the humility to depend on you. In Jesus' name, amen."
	},
	{
		"Doubting", 0, 5, {
			{41, 9, 24, 24, "Context: A father brought his sick son to Jesus and said he believed but still struggled with doubt. Jesus healed the boy, showing that honest, imperfect faith is welcome.", "Read it in the Bible: Mark 9:14-29. Whole chapter: Mark 9."},
			{59, 1, 5, 5, "Context: James is talking about going through trials. He says anyone who needs wisdom should ask God, who gives generously and doesn't scold.", "Read it in the Bible: James 1:2-8. Whole chapter: James 1."},
			{58, 11, 1, 1, "Context: This starts the chapter about heroes of faith, written to Christians tempted to give up. It defines faith as confident trust in what God promised, even though we can't see it yet.", "Read it in the Bible: Hebrews 11 (the whole chapter), then Hebrews 12:1-3."},
			{43, 20, 29, 29, "Context: Thomas wouldn't believe Jesus had risen until he saw him. Jesus appeared, let Thomas see his wounds, and said that those who believe without seeing are blessed.", "Read it in the Bible: John 20:19-31. Whole chapter: John 20."},
			{20, 3, 5, 5, "Context: A father gives advice to his son: trust God fully instead of relying only on your own understanding, and God will guide your steps.", "Read it in the Bible: Proverbs 3:1-12. Whole chapter: Proverbs 3."},
		},
		"What does the father in Mark 9:24 pray? What does James 1:5 say about how God responds to those who ask?",
		"Honest doubt can be brought to God. Ask, keep trusting, and he meets you where you are.",
		"Write your honest questions down and bring them to God. Read the Gospel of John slowly and note what Jesus says about himself.",
		"What exactly do you doubt? What has God already shown you that you can stand on?",
		"God, you are truth, and you are patient with those who seek you. I confess my unbelief and the times I've trusted my own understanding over you. Thank you for welcoming my honest questions and for what you've already shown me. Please help my unbelief, give me wisdom, and show yourself to me in ways I can recognize. In Jesus' name, amen."
	},
	{
		"Grateful", 0, 4, {
			{19, 107, 1, 1, "Context: This psalm tells of people rescued from trouble: lost travelers, prisoners, the sick, and sailors in storms. Each time they cry out to God he saves them, so the psalm says to give thanks.", "Read it in the Bible: Psalm 107:1-9. Whole psalm: Psalm 107."},
			{52, 5, 18, 18, "Context: Paul closes his letter with short instructions for daily life. Giving thanks in everything means finding reasons to thank God in every circumstance, not necessarily for every circumstance.", "Read it in the Bible: 1 Thessalonians 5:12-24. Whole chapter: 1 Thessalonians 5."},
			{19, 100, 4, 4, "Context: This is a short psalm for people coming to worship. It says to enter God's presence with thanks and praise, because the LORD is good and his love lasts forever.", "Read it in the Bible: Psalm 100 (the whole psalm)."},
			{59, 1, 17, 17, "Context: James reminds suffering Christians that God is the source of every good gift and doesn't change, and that he never tempts anyone to do wrong.", "Read it in the Bible: James 1:13-18. Whole chapter: James 1."},
		},
		"What do these verses say to give thanks for, and when? Who is the source of every good gift (James 1:17)?",
		"Gratitude turns your eyes to the Giver. Say thanks, out loud and often.",
		"Write five things you're thankful for and thank God for each one.",
		"How does thankfulness change the way you see your day? Who has God used to bless you?",
		"Father, you are good, and every good gift comes from you. I confess I often take your blessings for granted and forget to thank you. Thank you for my life, for the people who love me, and for every blessing I can name today. Please keep my heart thankful, help me bless others the way you've blessed me, and let my gratitude point to you. In Jesus' name, amen."
	},
	{
		"Happy", 0, 4, {
			{19, 16, 11, 11, "Context: David praises God as his refuge and safe place. He says that being in God's presence is where he finds fullness of joy.", "Read it in the Bible: Psalm 16 (the whole psalm)."},
			{50, 4, 4, 4, "Context: Paul wrote this from prison, yet tells his friends in Philippi to rejoice in the Lord always. The joy he means is rooted in who Jesus is, not in comfortable circumstances.", "Read it in the Bible: Philippians 4:4-9. Whole letter: Philippians 1-4."},
			{19, 118, 24, 24, "Context: A psalm of thanks for God's rescue and faithful love. This verse is a call to celebrate the day God has made.", "Read it in the Bible: Psalm 118:19-29. Whole psalm: Psalm 118."},
			{43, 15, 11, 11, "Context: The night before his death, Jesus tells his disciples that staying close to him, like branches on a vine, will fill them with his joy.", "Read it in the Bible: John 15:1-11. Context: John 15."},
		},
		"Where do these verses say joy comes from? What does Jesus say will make your joy full?",
		"Happiness is a gift from God. Enjoy it, thank him for it, and let your joy rest in him, not only in your circumstances.",
		"Stop and thank God for what is making you happy. Enjoy it fully, without guilt.",
		"What is my happiness resting on? Would it hold if my circumstances changed?",
		"Father, you are the giver of every good thing and the source of joy. I confess I sometimes put my joy in things instead of you, and I forget to thank you when life is good. Thank you for the happiness you've given me and for the gift of this moment. Please keep my joy rooted in you, help me enjoy your gifts with a thankful heart, and let my happiness point to you. In Jesus' name, amen."
	},
	{
		"Proud", 0, 4, {
			{20, 16, 18, 18, "Context: Proverbs warns that arrogance leads to ruin. A proud attitude makes a person blind to danger, so they stumble.", "Read it in the Bible: Proverbs 16:16-19. Whole chapter: Proverbs 16."},
			{59, 4, 6, 6, "Context: James writes to Christians who were fighting and chasing their own desires. He tells them God opposes the proud but gives grace to the humble.", "Read it in the Bible: James 4:1-10. Whole chapter: James 4."},
			{50, 2, 3, 3, "Context: Paul urges the church to act out of humility rather than selfish ambition, then points to Jesus, who gave up his place to serve others.", "Read it in the Bible: Philippians 2:1-11. Whole chapter: Philippians 2."},
			{60, 5, 6, 6, "Context: Peter tells suffering Christians to humble themselves under God's strong hand, trusting that he will lift them up at the right time.", "Read it in the Bible: 1 Peter 5:5-11. Whole letter: 1 Peter 1-5."},
		},
		"What does God do with the proud and with the humble in James 4:6? What does Philippians 2:3 say to do instead of promoting yourself?",
		"Pride tells you that you don't need God. Humility is seeing yourself truthfully and trusting him, and he gives grace to the humble.",
		"Think of one area where you've been relying on yourself or seeking credit. Hand it to God and thank him for giving you the ability.",
		"Where do I need to be right, be noticed, or be in control? What would humility look like there?",
		"Lord, you are high and holy, and every good thing I have comes from you. I confess my pride, how I put myself first, resist correction, and take credit that belongs to you. Thank you for giving grace to the humble, and for Jesus, who humbled himself for me. Please make me humble, teach me to see myself and others as you do, and lift me only in your time. In Jesus' name, amen."
	},
	{
		"Greedy", 0, 4, {
			{42, 12, 15, 15, "Context: Jesus is speaking to a crowd after someone asks him to settle a family inheritance dispute. He warns them that a person's life is not measured by how much they own.", "Read it in the Bible: Luke 12:13-21. Whole chapter: Luke 12."},
			{54, 6, 10, 10, "Context: Paul writes to Timothy about false teachers who treat godliness as a way to get rich. He reminds Timothy that loving money leads people away from peace and faith.", "Read it in the Bible: 1 Timothy 6:6-12. Whole chapter: 1 Timothy 6."},
			{58, 13, 5, 5, "Context: Near the end of the letter to the Hebrews, the writer urges believers to keep their lives free from chasing wealth because God himself has promised never to leave them.", "Read it in the Bible: Hebrews 13:1-8. Whole chapter: Hebrews 13."},
			{40, 6, 24, 24, "Context: In the Sermon on the Mount, Jesus teaches about where our heart belongs. He explains that money and God cannot both hold the top spot in our lives.", "Read it in the Bible: Matthew 6:19-24. Whole sermon: Matthew 5-7."},
		},
		"What does Jesus say a person's life does not consist of in Luke 12:15? Why does Hebrews 13:5 connect contentment with God's promise to be with you?",
		"Stuff can't keep you safe or make you whole. Contentment starts when you trust God to provide what you actually need.",
		"Give something away today - money, a meal, or something you've been holding onto tightly - and thank God for what you already have.",
		"What am I afraid will happen if I don't keep getting more? Where have I let chasing things crowd out generosity?",
		"Lord, every good thing I have comes from your hand, and you have promised never to forsake me. I confess that I've chased after more as if it could make me secure. Teach me to be content, generous, and faithful with what you entrust to me. In Jesus' name, amen."
	},
	{
		"Lustful", 0, 4, {
			{18, 31, 1, 1, "Context: Job is defending his integrity before his friends, describing the deliberate boundaries he set over his eyes and heart to honor God.", "Read it in the Bible: Job 31:1-12. Whole chapter: Job 31."},
			{40, 5, 28, 28, "Context: In the Sermon on the Mount, Jesus looks beneath outward behavior to the desires of the heart, calling his followers to honor others rather than use them.", "Read it in the Bible: Matthew 5:27-30. Whole sermon: Matthew 5-7."},
			{52, 4, 3, 5, "Context: Paul writes to young believers in Thessalonica, calling them to live differently from the culture around them by practicing self-control and respect.", "Read it in the Bible: 1 Thessalonians 4:1-8. Whole chapter: 1 Thessalonians 4."},
			{55, 2, 22, 22, "Context: Paul advises Timothy not to try to out-argue every temptation, but to flee unhealthy desires and run toward righteousness, faith, love, and peace.", "Read it in the Bible: 2 Timothy 2:20-26. Whole chapter: 2 Timothy 2."},
		},
		"What does 2 Timothy 2:22 tell you to run away from, and what does it tell you to chase instead? How does Paul describe God's will in 1 Thessalonians 4:3-5?",
		"Purity isn't just saying no to temptation; it's saying yes to a clean heart and honoring the people God made.",
		"Remove one obvious trigger today (an app, site, or late-night habit) and replace that time with something honest and life-giving.",
		"When am I most vulnerable to wandering eyes or thoughts - boredom, stress, or loneliness? What boundary would actually help me flee?",
		"Father, you know every secret thought and you created me to live in freedom and honor. I confess I've let my eyes and mind dwell where they shouldn't. Give me the courage to flee temptation, guard my heart, and pursue what is pure and loving. In Jesus' name, amen."
	},
	{
		"Envious", 0, 4, {
			{20, 14, 30, 30, "Context: This proverb contrasts two inner attitudes: a peaceful, content heart brings life to the body, while envy eats away at a person from the inside.", "Read it in the Bible: Proverbs 14:29-32. Whole chapter: Proverbs 14."},
			{59, 3, 16, 16, "Context: James warns believers against bitter jealousy and selfish ambition, showing how comparing and competing tear apart peace.", "Read it in the Bible: James 3:13-18. Whole chapter: James 3."},
			{48, 5, 26, 26, "Context: After listing the fruit of the Spirit, Paul tells the Galatian churches to stop provoking or envying one another.", "Read it in the Bible: Galatians 5:22-26. Whole chapter: Galatians 5."},
			{46, 13, 4, 4, "Context: In his famous chapter on love to a divided Corinthian church, Paul describes what real love looks like: patient, kind, and never envious.", "Read it in the Bible: 1 Corinthians 13:1-7. Whole chapter: 1 Corinthians 13."},
		},
		"What does Proverbs 14:30 compare envy to? According to 1 Corinthians 13:4, how does love respond when someone else is blessed?",
		"Comparison steals the joy of what God gave you. Love celebrates another person's blessing without feeling smaller.",
		"Think of the person you've been comparing yourself to, and pray a genuine blessing over their life and work today.",
		"Whose life or gifts have been making me feel behind or overlooked? What good thing in my own life am I ignoring while looking at theirs?",
		"God, you give generously to every person as you see fit, and you have not forgotten me. I confess that jealousy and comparison have soured my heart. Replace my envy with peace and genuine love, and help me rejoice when others are blessed. In Jesus' name, amen."
	},
	{
		"Overindulging", 0, 4, {
			{46, 6, 12, 12, "Context: Paul reminds the Corinthian believers that freedom does not mean letting appetites run the show; even lawful things shouldn't master us.", "Read it in the Bible: 1 Corinthians 6:12-20. Whole chapter: 1 Corinthians 6."},
			{20, 25, 28, 28, "Context: Proverbs pictures a person without self-control as an ancient city with its walls broken down - wide open to harm.", "Read it in the Bible: Proverbs 25:25-28. Whole chapter: Proverbs 25."},
			{48, 5, 22, 23, "Context: Paul describes the fruit that God's Spirit grows in a believer's life, ending the list with gentleness and self-control.", "Read it in the Bible: Galatians 5:16-25. Whole chapter: Galatians 5."},
			{56, 2, 11, 12, "Context: Paul tells Titus that God's grace doesn't just forgive us; it trains us to live self-controlled, upright lives in the present world.", "Read it in the Bible: Titus 2:11-14. Whole chapter: Titus 2."},
		},
		"What warning does Paul give at the end of 1 Corinthians 6:12? What trains us to live self-controlled lives in Titus 2:11-12?",
		"Self-control isn't joyless restriction; it's refusing to let comfort or appetite become your master.",
		"Say 'enough' to one excess today - food, scrolling, spending, or distraction - and spend those quiet minutes with God instead.",
		"What am I reaching for too much right now to numb stress or boredom? What deeper need is underneath that habit?",
		"Lord, you made my body and mind to belong to you, not to my impulses. I confess I've leaned on excess instead of bringing my stress to you. Grow your Spirit's self-control in me so I can enjoy your gifts wisely without being mastered by them. In Jesus' name, amen."
	},
	{
		"Lazy", 0, 4, {
			{20, 6, 6, 8, "Context: Proverbs points to the tiny ant, which has no commander watching over it yet quietly prepares and works hard in season.", "Read it in the Bible: Proverbs 6:6-11. Whole chapter: Proverbs 6."},
			{51, 3, 23, 24, "Context: Paul encourages believers to put their whole heart into everyday tasks as if working directly for the Lord rather than just for people.", "Read it in the Bible: Colossians 3:22-25. Whole chapter: Colossians 3."},
			{53, 3, 10, 13, "Context: Paul urges the Thessalonian church not to grow weary of doing good or drift into idleness, but to earn their bread quietly and steadily.", "Read it in the Bible: 2 Thessalonians 3:6-13. Whole chapter: 2 Thessalonians 3."},
			{20, 13, 4, 4, "Context: Another proverb contrasts empty wishing with faithful effort: wanting results without action leaves the soul hungry, while diligence bears fruit.", "Read it in the Bible: Proverbs 13:1-6. Whole chapter: Proverbs 13."},
		},
		"Who are you ultimately working for according to Colossians 3:23? What quality does Proverbs 6:6-8 highlight in the ant?",
		"Small, faithful steps done for God matter more than waiting to feel motivated. Diligence honors the time God has given you.",
		"Pick one concrete task you've been putting off, set a timer for 15 minutes, and start it right now without waiting for the mood to strike.",
		"Is my sluggishness coming from true exhaustion that needs rest, or from avoiding responsibility and comfort-seeking?",
		"Father, you are a faithful worker and you give purpose to our days. I confess I've wasted time putting off what you put in front of me. Give me a willing spirit, steady focus, and joy in doing ordinary work wholeheartedly for you. In Jesus' name, amen."
	},
};

#endif /* GUIDE_DATA_H */
