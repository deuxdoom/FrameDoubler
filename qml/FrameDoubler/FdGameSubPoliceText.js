// SPDX-License-Identifier: GPL-3.0-only
.pragma library

var labels = {
    "停车场": "주차장", "停车楼": "주차 건물", "市中心": "도심", "downtown": "도심",
    "小古巴": "리틀 쿠바", "little cuba": "리틀 쿠바",
    "washington beach": "워싱턴 비치", "ocean beach": "오션 비치",
    "vice beach": "바이스 비치", "vice city": "바이스 시티", "lake leonida": "리오나이다 호수",
    "莱奥尼达湖": "리오나이다 호수", "雷奥尼达湖": "리오나이다 호수", "레오니다호": "리오나이다 호수",
    "grass rivers": "그래스리버스", "port gellhorn": "포트 겔혼",
    "空中警用扩音": "항공 경찰 확성기", "机场塔台": "공항 관제탑",
    "希罗加油站": "제로 주유소", "希羅加油站": "제로 주유소", "xero gas station": "제로 주유소",
    "警力": "경찰 병력", "地面警力": "지상 경찰", "增援": "지원 병력", "支援": "지원 병력",
    "空中单位": "항공 지원대", "空中支援": "항공 지원", "战术单位": "전술부대", "战术支援": "전술 지원",
    "特警": "경찰특공대", "战术警队": "경찰특공대", "国安局": "국가안보국", "路障": "차단선",
    "空中一号": "항공 1호", "空中二号": "항공 2호", "消防": "소방대", "急救": "구급대",
    "消防救援": "소방 구조대", "军方": "군 병력", "狙击组": "저격팀", "狙击单位": "저격팀",
    "警犬": "경찰견", "警犬单位": "경찰견 부대", "水上单位": "수상 지원대", "水警": "수상경찰",
    "海岸警卫队": "해안경비대", "军方支援": "군 지원", "军事支援": "군 지원", "军方增援": "군 증원",
    "绳降单位": "로프 강하 부대", "狙击手": "저격수", "拖车": "견인차", "地面支援": "지상 지원",
    "谈判人员": "협상팀", "装甲单位": "장갑부대", "坦克支援": "전차 지원", "掩护支援": "엄호 지원",
    "快速响应单位": "신속대응팀", "鉴证人员": "감식팀", "兽医": "수의사",
    "杰森·杜瓦尔": "제이슨 듀발", "露西娅·卡米诺斯": "루시아 카미노스",
    "jason duval": "제이슨 듀발", "lucia caminos": "루시아 카미노스",
    "多名嫌犯": "용의자 여러 명", "嫌犯已识别": "용의자 신원 확인", "多名嫌犯已分开": "용의자 분산",
    "身上有大量血迹": "몸에 많은 혈흔", "帮派纹身": "갱단 문신",
    "染料包墨迹": "염료 팩 얼룩", "面部纹身": "얼굴 문신",
    "兽迷": "퍼리", "兽迷（Furry）": "퍼리", "面部遮挡": "얼굴 가림",
    "太阳镜": "선글라스", "佩戴面具": "마스크 착용",
    "下身赤裸": "하의 미착용", "有明显纹身": "뚜렷한 문신", "全身赤裸": "나체",
    "穿着深色衣服": "어두운 옷", "穿着浅色衣服": "밝은 옷", "没穿衬衫": "셔츠 미착용",
    "穿着运动球衣": "스포츠 유니폼", "上身赤裸": "상의 미착용", "穿着奇装异服": "특이한 복장",
    "穿着深色连帽衫": "어두운 후드티", "留着长胡须": "긴 수염", "穿着亮色衬衫": "밝은 셔츠",
    "有帮派纹身": "갱단 문신", "年长": "고령", "年轻": "젊은 편", "中年": "중년",
    "中等": "보통 체격", "肥胖": "비만 체격", "魁梧": "건장한 체격", "肌肉型": "근육질",
    "健壮": "탄탄한 체격", "瘦小": "작고 마른 체격", "较壮硕": "큰 체격", "苗条": "날씬한 체격",
    "男性": "남성", "女性": "여성", "混血": "혼혈", "拉丁裔": "라틴계", "亚裔": "아시아계",
    "白人": "백인", "黑人": "흑인",
    "已请求搜索": "수색 요청", "全县搜索": "카운티 전역 수색", "全州搜索": "주 전역 수색",
    "收到追踪器通报": "추적기 신호 수신", "追踪器信号中断": "추적기 신호 끊김",
    "恢复追踪器通报": "추적기 신호 복구", "疑似被盗赛车定位信号": "도난 경주차로 추정되는 위치 신호",
    "正在追踪": "추적 중", "持械人员": "무기 소지자", "持枪者": "총기 소지자",
    "确认持械": "무기 소지 확인", "发现武器": "무기 발견", "发现枪支": "총기 발견",
    "多名持械人员": "무기 소지자 여러 명",
    "重度改装": "대폭 개조", "使用降落伞": "낙하산 사용", "空中下降": "공중 하강 중",
    "已离开原载具": "기존 차량에서 내림", "在水中": "물속에 있음", "在车辆顶部": "차량 지붕 위",
    "shirt": "셔츠", "dress shirt": "정장 셔츠", "tshirt": "티셔츠", "t-shirt": "티셔츠",
    "jacket": "재킷", "denim jacket": "데님 재킷", "hoodie": "후드티", "sweatshirt": "스웨트셔츠",
    "tactical vest": "전술 조끼", "vest": "조끼", "life vest": "구명조끼",
    "pants": "바지", "jeans": "청바지", "shorts": "반바지", "skirt": "치마",
    "hat": "모자", "baseball cap": "야구 모자", "baseball hat": "야구 모자",
    "helmet": "헬멧", "motorcycle helmet": "오토바이 헬멧", "mask": "마스크",
    "面罩": "얼굴 가리개", "牛仔裤": "청바지", "连帽衫": "후드티", "警服": "경찰 제복"
}

function label(value) {
    const text = String(value ?? "").trim()
    const translated = labels[text] || labels[text.toLowerCase()]
    if (typeof translated === "string") return translated
    return hasHan(text) ? "" : text
}

function hasHan(text) {
    return /[\u3400-\u9fff\uf900-\ufaff\u{20000}-\u{323af}]/u.test(String(text ?? ""))
}

function speakerRole(role, speaker) {
    if (role) return role
    if (speaker === "空中警用扩音" || speaker === "항공 경찰 확성기") return "air_dispatch"
    return speaker || ""
}

function possiblePrefix(value) {
    return /^(?:可能|疑似)[：:\s]*/.test(String(value ?? ""))
}

function withoutPossiblePrefix(value) {
    return String(value ?? "").replace(/^(?:可能|疑似)[：:\s]*/, "")
}

function location(fact) {
    if (!fact) return ""
    const raw = fact.place || fact.label
    const name = withoutPossiblePrefix(raw)
    const english = String(fact.placeLabelEn || "").trim()
    const road = name.match(/^(\d+)\s*号路上的希[罗羅]加油站$/)
        || (english || name).match(/^Xero Gas Station on (\d+)$/i)
    const place = road ? road[1] + "번 도로 제로 주유소" : label(name) || label(english)
    return place && (fact.certainty === "possible" || possiblePrefix(raw)) ? "추정 · " + place : place
}

function appearance(value) {
    const raw = withoutPossiblePrefix(value)
    const parts = raw.split(/\s*[·，、]\s*/).map(part => {
        const height = part.match(/^(?:身高约|身高|约)?(\d+)英尺(?:(\d+)英寸)?$/)
        if (height) return "약 " + Math.round((Number(height[1]) * 12 + Number(height[2] || 0)) * 2.54) + "cm"
        const age = part.match(/^(\d+)多岁$/)
        if (age) return age[1] + "대"
        const person = part.match(/^(?:一名)?(混血|拉丁裔|亚裔|白人|黑人)(男性|女性)$/)
        if (person) return label(person[1]) + " " + label(person[2])
        return label(part)
    }).filter(Boolean)
    const text = parts.join(" · ")
    return text && possiblePrefix(value) ? "추정 · " + text : text
}

function garment(part) {
    const raw = part.type || part.description
    const text = label(withoutPossiblePrefix(raw)) || label(part.typeKey)
    return text && (part.certainty === "possible" || possiblePrefix(raw)) ? "추정 · " + text : text
}

function mobility(fact) {
    if (!fact) return "차종 미확인"
    const raw = fact.description || fact.model || fact.vehicleClass
    const text = label(withoutPossiblePrefix(raw))
    const possible = fact.certainty === "possible" || possiblePrefix(raw)
    if (text) return possible ? "추정 · " + text : text
    const kinds = {foot: "도보", motorcycle: "오토바이", bicycle: "자전거", boat: "보트",
        aircraft: "항공기", train: "열차", car: "자동차", vehicle: "차량",
        swimming: "수영 중", parachute: "낙하산", airborne: "공중"}
    const classes = {sedan: "세단", suv: "SUV", truck: "트럭", van: "밴", hatchback: "해치백",
        "station wagon": "스테이션 왜건", convertible: "컨버터블", "sports car": "스포츠카",
        motorcycle: "오토바이", bicycle: "자전거", "dirt bike": "더트 바이크", pickup: "픽업트럭"}
    const colors = {black: "검은색", white: "흰색", grey: "회색", "dark grey": "짙은 회색",
        silver: "은색", blue: "파란색", "dark blue": "짙은 파란색", red: "빨간색", green: "녹색",
        brown: "갈색", orange: "주황색", yellow: "노란색", purple: "보라색", pink: "분홍색",
        gold: "금색", beige: "베이지색"}
    const models = {"albany manana": "올버니 마나나", manana: "마나나"}
    const modelKey = label(fact.modelKey)
    const model = models[modelKey.toLowerCase()] || modelKey.replace(/\b[a-z]/g, letter => letter.toUpperCase())
    const kind = model || classes[String(fact.vehicleClassKey || "").toLowerCase()]
        || kinds[fact.reportedMode || fact.mode] || "차종 미확인"
    const era = String(fact.era || "").match(/\d{2}/)
    return [possible ? "추정" : "", era ? era[0] + "년대" : "", colors[fact.colorKey] || "", kind]
        .filter(Boolean).join(" ")
}
