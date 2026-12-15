// Generated from authored quest and scene sources. Do not edit.
struct Survey { uint32 quest, target, credit; };
constexpr Survey Surveys[] = {
    {99610, 8543, 9600800},
    {99610, 8540, 9600801},
    {99616, 8527, 9600802},
    {99616, 8521, 9600803},
    {99621, 8551, 9600804},
    {99624, 8550, 9600806},
    {99624, 8528, 9600807},
    {99637, 9447, 9600809},
};
struct Part { uint32 quest, anchor, entry; uint8 mode; uint32 destination, killA, countA, killB, countB; char const* line; };
constexpr Part Parts[] = {
    {99632, 11878, 9600810, 0, 0, 0, 0, 0, 0, "Rane Yorick. I have six names I can give to a search party and a seventh I cannot place. I will not send men to look for the seventh until I know where they are going. Quinn wants to take the first watch. Very well; he can do the scouting, and I will see to the searchers."},
    {99632, 11878, 9600811, 0, 0, 0, 0, 0, 0, "Quinn. She has been trying to find me something to do that keeps me out of trouble. I have found something myself. When you get the champion in sight, hold there. I will come up to you, and we will find a way out together. No heroics, please. I should hate to have to explain them to my sister."},
    {99632, 11878, 9600812, 0, 0, 0, 0, 0, 0, "Erland. We have a route out to the road. I want a route back from it. Let Quinn see the ground and bring him out with you. If the champion follows, break contact. I will arrange the escort when I have your report."},
    {99634, 11063, 9600810, 0, 0, 0, 0, 0, 0, "We brought in a woman who had been walking for two days. She gave me the name of the house she was looking for before she gave me her own. I have put both in the account. There is a name left on my list. I will ask for another search, but I have told the men who came with me today that they are relieved."},
    {99634, 11063, 9600811, 0, 0, 0, 0, 0, 0, "I saw a man from the Dawn put down his shield to help one of ours carry a stretcher. I did not thank him. I was rather busy keeping my own end of it up. I think I will go and find him before we leave. You can tell Rane I have not volunteered for anything else."},
    {99634, 11063, 9600812, 0, 0, 0, 0, 0, 0, "The approach we scouted was good. The party had to turn back once farther along it; we lost no one by turning back. I have put that in the report. Ask for leave after the Blightcaller has read it. I would like to see where Rane takes the list next."},
    {99636, 11063, 9600810, 0, 0, 0, 0, 0, 0, "When you came to the farm, I had Quinn behind me and Ivar in the barn. I remember thinking I could not leave my brother, even to get him out of there. You went after Ivar. You brought Erland back to me, too. I thanked you then, but I have wanted to say it again for a long time. Not on Hadrec's behalf this time."},
    {99636, 11063, 9600811, 0, 0, 0, 0, 0, 0, "I remember Renferrel's potion. I remember Rane telling me not to move while you were out looking for Ivar. There was a time when I thought needing help was something I ought to apologize for. When we were on the road with the champion in sight, I was glad of yours. Thank you for coming back to that farm."},
    {99636, 11063, 9600812, 0, 0, 0, 0, 0, 0, "I had a report to deliver to Rane and a road full of wolves between us. I could hear them through the door. You might have gone on your way. You stayed. I have never forgotten it, though I have had a fair number of things to remember since. It is good to see you again."},
    {100701, 11038, 9600813, 1, 0, 0, 0, 0, 0, ""},
    {100703, 11038, 9600813, 2, 0, 0, 0, 0, 0, ""},
    {100704, 11038, 9600819, 3, 11036, 8558, 4, 8551, 2, ""},
    {100705, 11036, 9600814, 0, 0, 0, 0, 0, 0, "Not a creed. I will not sign a creed. A list of the things we will not do, so that when we do them anyway, we cannot pretend we did not know."},
    {100705, 11036, 9600815, 0, 0, 0, 0, 0, 0, "A charter costs ink and nothing else, and that's what worries me. Write down what it costs us. Every article. Otherwise it's just Aldric's oath with more people standing about."},
    {100705, 11036, 9600816, 0, 0, 0, 0, 0, 0, "I have written what we do to those who break it. They have told me that is not a charter, it is a gallows. Perhaps. I will sign theirs if they will read mine."},
    {100706, 11036, 9600817, 0, 0, 0, 0, 0, 0, "Elenora and I have not spoken since the Bulwark. I chose the order over her, $n. I am going to ask her to write the first article, and I am going to sign it, whatever it says."},
    {100706, 11036, 9600818, 0, 0, 0, 0, 0, 0, "He came all this way to apologise and then talked to you instead. That is so like him. Tell him I'll write it. Tell him I want his name under it."},
};
constexpr uint32 HealSpells[] = {635,639,647,1026,1042,3472,10328,10329,25292,27135,27136,48781,48782,19750,19939,19940,19941,19942,19943,27137,48784,48785};
constexpr uint32 ProtectSpells[] = {1044};

struct CentralCallback { uint32 quest, actor, rewarded; char const* line; };
constexpr CentralCallback CentralCallbacks[] = {
    {99634,9600810,97119,"I kept my copy of the casualty return from the mill. I thought I would need it to argue for the next consignment. In the end I have needed it more often to answer a question about a man who did not come back."},
    {99634,9600810,99123,"Derrington's instructions leave the houses out of the requisition. I have put the names we gathered there with the account, not with the stores. A house need not be ours to be somebody's home."},
    {99634,9600811,96642,"Do you remember that first walk? I thought stopping was something I would have to apologize for. This time I was the one who called the halt, and Erland put it in the report."},
    {99634,9600811,99119,"The wagon-master would have hated this approach. After the business with the empty pack, I know better than to tell him a road is good merely because I got along it."},
    {99634,9600812,98135,"Mortis has the particulars of the work at Stromgarde; this time I have given Carlin the particulars that the command does not need. There is a difference between making a report useful and making it convenient."},
    {99634,9600812,97627,"I remember asking the corporal how she distinguished a patrol from the people avoiding one. It has been a useful question to ask in every place since, even when I have not liked the answer."},
};
